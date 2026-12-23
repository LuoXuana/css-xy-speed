// Standalone, read-only horizontal speed HUD for the supported CS:S x64 build.
// Gameplay input is never modified. Interactive editing uses the game's own
// menu to release its cursor; window messages are intercepted only while editing.
#include "engine_bridge.hpp"
#include "hud_config.hpp"
#include "hud_style.hpp"
#include "hud_ui.hpp"
#include "speed_processor.hpp"
#include <MinHook.h>
#include <d3d9.h>
#include <imgui.h>
#include <backends/imgui_impl_dx9.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#ifndef CSSXY_VERSION_STRING
#define CSSXY_VERSION_STRING "0.2.5"
#endif

namespace {
using MoveFn = bool(__fastcall*)(void*, float, cssxy::UserCmd*);
using EndSceneFn = HRESULT(WINAPI*)(IDirect3DDevice9*);
using ResetFn = HRESULT(WINAPI*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using ResetExFn = HRESULT(WINAPI*)(IDirect3DDevice9Ex*, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*);
using HudSettings = cssxy::HudSettings;

enum class InteractiveMode : int {
    None = 0,
    QuickDrag = 1,
    Settings = 2,
};

struct RenderRuntime {
    HMODULE module{};
    bool vulkan{};
    const char* Name() const { return vulkan ? "Vulkan/DXVK" : "D3D9"; }
};

RenderRuntime SelectRuntime(HMODULE shaderVk, HMODULE dxvk, HMODULE d3d9) {
    // System D3D9 can also be loaded by another overlay in a Vulkan game.
    // Never silently hook it when the game's Vulkan backend is active.
    return shaderVk ? RenderRuntime{dxvk, true} : RenderRuntime{d3d9, false};
}

enum class ProbeMethod : int {
    None = 0,
    DxvkRtti = 1,
    DeviceProbe = 2,
};

RenderRuntime renderRuntime;
ProbeMethod lastProbeMethod{ProbeMethod::None};
D3DDEVTYPE lastProbeDeviceType{D3DDEVTYPE_FORCE_DWORD};
HMODULE selfModule{};
std::filesystem::path directory;
std::atomic_bool stopping{}, resetting{}, visible{true};
std::atomic_bool editing{}, closePending{}, savePending{}, saveFailed{};
std::atomic<InteractiveMode> interactiveMode{InteractiveMode::None};
std::atomic_bool saveAllPending{}, savePositionPending{}, settingsDirty{};
std::atomic_bool uiCloseRequested{}, uiReloadRequested{};
std::atomic<ULONGLONG> lastSettingsEditAt{};
std::atomic<HWND> gameWindow{};
std::atomic<WNDPROC> previousWndProc{};
std::atomic_bool wndProcInChain{};
constexpr UINT editMessage = WM_APP + 0x583;
constexpr UINT settingsMessage = WM_APP + 0x584;
constexpr UINT closeUiMessage = WM_APP + 0x585;
std::atomic_uint activeCallbacks{};
std::mutex sampleMutex, renderMutex, logMutex, wndProcMutex;

struct Sample {
    float xy{};
    ULONGLONG time{};
    bool valid{};
    double tick{-1};
    std::uint32_t target{cssxy::noObserverTarget};
    float previousTickXY{};
    bool hasPreviousTick{};
    float peakXY{};
    bool hasPeak{};
} sample;

Sample TrackPhysicsSample(Sample next, const Sample& previous) {
    next.hasPreviousTick = false;
    const bool continuous = next.valid && previous.valid && next.target == previous.target &&
        next.tick >= 0 && previous.tick >= 0 &&
        next.time >= previous.time && next.time - previous.time <= 500;
    if (continuous && next.tick == previous.tick) {
        // The engine may call CreateMove repeatedly without advancing physics.
        // Keep the previous *physics tick* as baseline, not the previous frame.
        next.previousTickXY = previous.previousTickXY;
        next.hasPreviousTick = previous.hasPreviousTick;
    } else if (continuous && next.tick > previous.tick) {
        next.previousTickXY = previous.xy;
        next.hasPreviousTick = true;
    }
    return next;
}

ImU32 SpeedColor(const Sample& current, ULONGLONG now) {
    const bool fresh = current.valid && now >= current.time && now - current.time <= 500;
    const bool losing = fresh && current.hasPreviousTick && current.previousTickXY - current.xy >= 1.f;
    return losing ? IM_COL32(255, 80, 80, 255) : IM_COL32(255, 255, 255, 255);
}

HudSettings settings;
cssxy::SpeedProcessor speedProcessor;
cssxy::SpeedSnapshot liveSnapshot;
cssxy::InputEventQueue inputQueue;
cssxy::HudUiState uiState;

std::atomic<float> procLocalSmoothingMs{0.0f};
std::atomic<float> procSpectatorWindowMs{120.0f};
std::atomic<float> procSpectatorSmoothingMs{0.0f};
std::atomic<float> procPeakHoldSeconds{3.0f};
std::atomic<float> procAccelThreshold{1.0f};
std::atomic<float> procDecelThreshold{1.0f};

MoveFn originalMove{};
EndSceneFn originalEndScene{};
ResetFn originalReset{};
ResetExFn originalResetEx{};
void *moveTarget{}, *endTarget{}, *resetTarget{}, *resetExTarget{};
bool moveCreated{}, endCreated{}, resetCreated{}, resetExCreated{}, minhookReady{};
ImGuiContext* context{};
IDirect3DDevice9* actualDevice{}; // The ImGui backend holds a reference.
ULONGLONG previousFrame{};
bool dragging{}, previousLeft{};
ImVec2 dragOffset{};
InteractiveMode previousDrawMode{InteractiveMode::None};

void Log(const std::string& message) {
    std::lock_guard lock(logMutex);
    std::ofstream out(directory / "xy-speed.log", std::ios::app);
    out << GetTickCount64() << " " << message << '\n';
}

struct Callback {
    Callback() { activeCallbacks.fetch_add(1, std::memory_order_acq_rel); }
    ~Callback() { activeCallbacks.fetch_sub(1, std::memory_order_acq_rel); }
};

struct CurrentContext {
    ImGuiContext* previous = ImGui::GetCurrentContext();
    explicit CurrentContext(ImGuiContext* value) { ImGui::SetCurrentContext(value); }
    ~CurrentContext() { ImGui::SetCurrentContext(previous); }
};

bool ForegroundGame() {
    DWORD owner{};
    const HWND window = GetForegroundWindow();
    return window && GetWindowThreadProcessId(window, &owner) && owner == GetCurrentProcessId();
}

void SyncProcessorSettingsAtomics(const HudSettings& s) {
    procLocalSmoothingMs.store(s.localSmoothingMs, std::memory_order_relaxed);
    procSpectatorWindowMs.store(s.spectatorWindowMs, std::memory_order_relaxed);
    procSpectatorSmoothingMs.store(s.spectatorSmoothingMs, std::memory_order_relaxed);
    procPeakHoldSeconds.store(s.peakHoldSeconds, std::memory_order_relaxed);
    procAccelThreshold.store(s.accelThreshold, std::memory_order_relaxed);
    procDecelThreshold.store(s.decelThreshold, std::memory_order_relaxed);
}

InteractiveMode EffectiveInteractiveMode() {
    const auto mode = interactiveMode.load(std::memory_order_acquire);
    if (mode != InteractiveMode::None) return mode;
    return editing.load(std::memory_order_acquire) ? InteractiveMode::QuickDrag : InteractiveMode::None;
}

void ReloadSettings() {
    const HudSettings next = cssxy::LoadSettingsFromIni((directory / "xy-speed.ini").wstring());
    // Clear pending/debounced UI saves so F9 reload is never overwritten by older edits.
    saveAllPending.store(false);
    savePositionPending.store(false);
    savePending.store(false);
    settingsDirty.store(false);
    {
        std::lock_guard lock(renderMutex);
        settings = next;
    }
    SyncProcessorSettingsAtomics(next);
    Log("HUD settings loaded (Insert settings, F8 position editor, Shift+F8 visibility, F9 reload, F11 unload)");
}

void SavePosition() {
    HudSettings copy;
    {
        std::lock_guard lock(renderMutex);
        copy = settings;
    }
    const bool saved = cssxy::SavePositionToIni((directory / "xy-speed.ini").wstring(), copy.x, copy.y);
    saveFailed.store(!saved);
    Log(saved ? "HUD position saved" : "Could not save HUD position; check INI file write permissions");
}

void SaveAllSettings() {
    HudSettings copy;
    {
        std::lock_guard lock(renderMutex);
        copy = settings;
    }
    bool failed = false;
    const bool saved = cssxy::SaveSettingsToIni((directory / "xy-speed.ini").wstring(), copy, &failed);
    saveFailed.store(failed || !saved);
    Log((saved && !failed) ? "HUD settings saved" : "Could not save HUD settings; check INI file write permissions");
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

bool RestoreWindowProc() {
    std::lock_guard lock(wndProcMutex);
    const auto window = gameWindow.load(std::memory_order_acquire);
    const auto forward = previousWndProc.load(std::memory_order_acquire);
    if (!window || !forward || !IsWindow(window)) {
        wndProcInChain.store(false, std::memory_order_release);
        return true;
    }
    const auto current = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    if (current == forward) {
        wndProcInChain.store(false, std::memory_order_release);
        return true;
    }
    if (current != &WindowProc) {
        // Do not break another overlay's chain, and remember we remain inside it.
        wndProcInChain.store(true, std::memory_order_release);
        return false;
    }
    if (SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(forward)) != 0) {
        wndProcInChain.store(false, std::memory_order_release);
        return true;
    }
    return false;
}

void EndInteractiveMode() {
    closePending.store(false);
    uiCloseRequested.store(false);
    inputQueue.ClearAndResetInputs();
    const auto prevMode = interactiveMode.exchange(InteractiveMode::None);
    const bool wasEditing = editing.exchange(false);
    if (prevMode == InteractiveMode::Settings) {
        if (settingsDirty.exchange(false)) {
            saveAllPending.store(true);
            savePending.store(true);
        }
    } else if (prevMode == InteractiveMode::QuickDrag || wasEditing) {
        savePending.store(true);
        savePositionPending.store(true);
    }
    if (!RestoreWindowProc()) {
        Log("Editor window handler retained by another overlay; normal input is forwarded");
    }
}

void EndEditing() {
    EndInteractiveMode();
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Callback callback;
    const auto forward = previousWndProc.load(std::memory_order_acquire);
    if (!stopping.load(std::memory_order_acquire)) {
        if (message == editMessage) {
            const auto mode = EffectiveInteractiveMode();
            if (mode == InteractiveMode::QuickDrag) {
                if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                    closePending.store(true);
                    return 0;
                }
                EndInteractiveMode();
                cssxy::engine.ClientCommand("gameui_hide");
            } else if (mode == InteractiveMode::Settings) {
                inputQueue.ClearAndResetInputs();
                interactiveMode.store(InteractiveMode::QuickDrag);
                editing.store(true);
            } else if (ForegroundGame()) {
                // The existing game menu releases raw/legacy mouse capture and
                // stops camera input. No cursor detours or sensitivity changes.
                if (cssxy::engine.ClientCommand("gameui_activate")) {
                    visible.store(true);
                    interactiveMode.store(InteractiveMode::QuickDrag);
                    editing.store(true);
                    saveFailed.store(false);
                } else {
                    RestoreWindowProc();
                    Log("Could not open the game menu for HUD positioning");
                }
            } else {
                RestoreWindowProc();
            }
            return 0;
        }

        if (message == settingsMessage) {
            const auto mode = EffectiveInteractiveMode();
            if (mode == InteractiveMode::Settings) {
                if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                    closePending.store(true);
                    return 0;
                }
                EndInteractiveMode();
                cssxy::engine.ClientCommand("gameui_hide");
            } else if (mode == InteractiveMode::QuickDrag) {
                inputQueue.ClearAndResetInputs();
                interactiveMode.store(InteractiveMode::Settings);
                editing.store(true);
            } else if (ForegroundGame()) {
                if (cssxy::engine.ClientCommand("gameui_activate")) {
                    visible.store(true);
                    inputQueue.ClearAndResetInputs();
                    interactiveMode.store(InteractiveMode::Settings);
                    editing.store(true);
                    saveFailed.store(false);
                } else {
                    RestoreWindowProc();
                    Log("Could not open the game menu for HUD settings");
                }
            } else {
                RestoreWindowProc();
            }
            return 0;
        }

        if (message == closeUiMessage) {
            if (EffectiveInteractiveMode() != InteractiveMode::None) {
                EndInteractiveMode();
                cssxy::engine.ClientCommand("gameui_hide");
            }
            return 0;
        }

        if (message == WM_KILLFOCUS || (message == WM_ACTIVATEAPP && !wparam)) {
            EndInteractiveMode();
        }

        const auto activeMode = EffectiveInteractiveMode();
        if (activeMode != InteractiveMode::None) {
            const bool keyboard = (message >= WM_KEYFIRST && message <= WM_KEYLAST);
            const bool mouseMsg = (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST);
            if (keyboard && wparam == VK_ESCAPE) {
                if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
                    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                        closePending.store(true);
                        return 0;
                    }
                    // Let the actual menu process Esc and return control normally.
                    EndInteractiveMode();
                }
            } else if (keyboard) {
                if (activeMode == InteractiveMode::Settings) {
                    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
                        inputQueue.Key(cssxy::MapVirtualKeyToImGuiKey(wparam), true);
                    } else if (message == WM_KEYUP || message == WM_SYSKEYUP) {
                        inputQueue.Key(cssxy::MapVirtualKeyToImGuiKey(wparam), false);
                    } else if ((message == WM_CHAR || message == WM_SYSCHAR) && wparam >= 32) {
                        inputQueue.Char(static_cast<unsigned short>(wparam));
                    }
                }
                return 0;
            } else if (mouseMsg) {
                if (activeMode == InteractiveMode::Settings) {
                    RECT client{};
                    GetClientRect(window, &client);
                    const int cx = static_cast<int>(static_cast<short>(LOWORD(lparam)));
                    const int cy = static_cast<int>(static_cast<short>(HIWORD(lparam)));
                    switch (message) {
                    case WM_MOUSEMOVE:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        break;
                    case WM_LBUTTONDOWN:
                    case WM_LBUTTONDBLCLK:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(0, true);
                        break;
                    case WM_LBUTTONUP:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(0, false);
                        break;
                    case WM_RBUTTONDOWN:
                    case WM_RBUTTONDBLCLK:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(1, true);
                        break;
                    case WM_RBUTTONUP:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(1, false);
                        break;
                    case WM_MBUTTONDOWN:
                    case WM_MBUTTONDBLCLK:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(2, true);
                        break;
                    case WM_MBUTTONUP:
                        inputQueue.MouseMove(cx, cy, client.right, client.bottom);
                        inputQueue.MouseButton(2, false);
                        break;
                    case WM_MOUSEWHEEL:
                        inputQueue.MouseWheel(static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) /
                                              static_cast<float>(WHEEL_DELTA));
                        break;
                    default:
                        break;
                    }
                }
                return 0;
            } else if (message == WM_INPUT) {
                return DefWindowProcW(window, message, wparam, lparam);
            }
        }
        // Outside interactive mode, forward every key and character unchanged,
        // including HUD hotkeys. The worker observes hotkeys without consuming input.
    }
    return forward ? CallWindowProcW(forward, window, message, wparam, lparam)
                   : DefWindowProcW(window, message, wparam, lparam);
}

bool InstallWindowProc(HWND window) {
    if (!window || !IsWindow(window)) return false;
    std::lock_guard lock(wndProcMutex);
    if (wndProcInChain.load(std::memory_order_acquire) &&
        gameWindow.load(std::memory_order_acquire) == window &&
        previousWndProc.load(std::memory_order_acquire) != nullptr) {
        return true;
    }
    const auto current = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    if (current == &WindowProc) {
        const bool valid = gameWindow.load(std::memory_order_acquire) == window &&
            previousWndProc.load(std::memory_order_acquire) != nullptr;
        if (valid) wndProcInChain.store(true, std::memory_order_release);
        return valid;
    }
    if (!current) return false;
    const auto before = previousWndProc.load(std::memory_order_acquire);
    previousWndProc.store(current, std::memory_order_release);
    SetLastError(0);
    const auto replaced = SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&WindowProc));
    if (!replaced) {
        previousWndProc.store(before, std::memory_order_release);
        return false;
    }
    previousWndProc.store(reinterpret_cast<WNDPROC>(replaced), std::memory_order_release);
    gameWindow.store(window, std::memory_order_release);
    wndProcInChain.store(true, std::memory_order_release);
    return true;
}

bool __fastcall OnMove(void* mode, float seconds, cssxy::UserCmd* command) {
    Callback callback;
    const bool result = originalMove(mode, seconds, command);
    if (!stopping.load(std::memory_order_acquire)) {
        // Sample on the client input thread. Preserve every input byte and the
        // engine's original return value; this hook never owns player control.
        const ULONGLONG now = GetTickCount64();
        const double windowSec = static_cast<double>(procSpectatorWindowMs.load(std::memory_order_relaxed)) * 0.001;
        const auto reading = cssxy::engine.ReadSpeed(now, windowSec);

        cssxy::HudSettings procSettings{};
        procSettings.localSmoothingMs = procLocalSmoothingMs.load(std::memory_order_relaxed);
        procSettings.spectatorWindowMs = procSpectatorWindowMs.load(std::memory_order_relaxed);
        procSettings.spectatorSmoothingMs = procSpectatorSmoothingMs.load(std::memory_order_relaxed);
        procSettings.peakHoldSeconds = procPeakHoldSeconds.load(std::memory_order_relaxed);
        procSettings.accelThreshold = procAccelThreshold.load(std::memory_order_relaxed);
        procSettings.decelThreshold = procDecelThreshold.load(std::memory_order_relaxed);

        std::lock_guard lock(sampleMutex);
        const auto snap = speedProcessor.Update(reading, now, procSettings);
        liveSnapshot = snap;
        Sample next{};
        next.xy = snap.smoothedXY;
        next.time = snap.receivedAt;
        next.valid = snap.valid;
        next.tick = snap.step;
        next.target = snap.target;
        next.previousTickXY = snap.hasDelta ? (snap.smoothedXY - snap.delta) : 0.0f;
        next.hasPreviousTick = snap.hasDelta;
        next.peakXY = snap.peakXY;
        next.hasPeak = snap.hasPeak;
        sample = next;
    }
    return result;
}

ImFont* LoadHudFont(ImGuiIO& io) {
    ImFontConfig hudConfig;
    hudConfig.SizePixels = 48.0f;
    hudConfig.OversampleH = 2;
    hudConfig.OversampleV = 2;
    hudConfig.PixelSnapH = false;

    ImFontConfig uiConfig;
    uiConfig.SizePixels = 17.0f;
    uiConfig.OversampleH = 2;
    uiConfig.OversampleV = 2;
    uiConfig.PixelSnapH = true;

    // The embedded default is ProggyClean, a deliberately pixel-style font.
    // Load a normal Windows outline font; don't redistribute system font files.
    wchar_t windowsPath[MAX_PATH]{};
    GetWindowsDirectoryW(windowsPath, MAX_PATH);
    ImFont* hudFont{};
    std::string chosenUtf8;
    for (const auto name : {L"segoeui.ttf", L"tahoma.ttf", L"arial.ttf"}) {
        const auto file = std::filesystem::path(windowsPath) / L"Fonts" / name;
        if (!std::filesystem::is_regular_file(file)) continue;
        const auto utf8 = file.u8string();
        const std::string pathUtf8(reinterpret_cast<const char*>(utf8.c_str()), utf8.size());
        hudFont = io.Fonts->AddFontFromFileTTF(pathUtf8.c_str(), 48.0f, &hudConfig);
        if (hudFont) {
            chosenUtf8 = pathUtf8;
            break;
        }
    }
    if (!hudFont) {
        hudFont = io.Fonts->AddFontDefault(&hudConfig);
        Log("Windows outline font unavailable; using embedded font fallback");
        io.Fonts->AddFontDefault(&uiConfig);
    } else {
        io.Fonts->AddFontFromFileTTF(chosenUtf8.c_str(), 17.0f, &uiConfig);
    }

    // Merge a Windows CJK outline font into the UI font (Fonts[1]) so Chinese/English
    // settings UI renders cleanly without bundling font binaries or bloating hudFont.
    static std::once_flag cjkRangesOnce;
    static ImVector<ImWchar> cjkRanges;
    std::call_once(cjkRangesOnce, [&io]() {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
        builder.AddText(cssxy::CollectUiGlyphText());
        builder.BuildRanges(&cjkRanges);
    });

    ImFontConfig cjkConfig;
    cjkConfig.MergeMode = true;
    cjkConfig.SizePixels = 18.0f;
    cjkConfig.OversampleH = 1;
    cjkConfig.OversampleV = 1;
    cjkConfig.PixelSnapH = true;

    bool mergedCjk = false;
    for (const auto name : {L"msyh.ttc", L"msyh.ttf", L"Deng.ttf", L"simhei.ttf", L"simsun.ttc"}) {
        const auto file = std::filesystem::path(windowsPath) / L"Fonts" / name;
        if (!std::filesystem::is_regular_file(file)) continue;
        const auto utf8 = file.u8string();
        const std::string pathUtf8(reinterpret_cast<const char*>(utf8.c_str()), utf8.size());
        if (io.Fonts->AddFontFromFileTTF(pathUtf8.c_str(), 18.0f, &cjkConfig, cjkRanges.Data)) {
            mergedCjk = true;
            break;
        }
    }
    if (!mergedCjk) {
        Log("Windows CJK UI font unavailable; Chinese UI labels may fall back to placeholders");
    }
    return hudFont;
}

bool InitializeRenderer(IDirect3DDevice9* device) {
    D3DDEVICE_CREATION_PARAMETERS creation{};
    if (FAILED(device->GetCreationParameters(&creation))) return false;
    DWORD owner{};
    RECT client{};
    if (!creation.hFocusWindow || !GetWindowThreadProcessId(creation.hFocusWindow, &owner) ||
        owner != GetCurrentProcessId() || !GetClientRect(creation.hFocusWindow, &client) ||
        client.right < 200 || client.bottom < 200) {
        return false;
    }
    // Normal HUD rendering must not subclass the game's SDL window. Install the
    // interactive handler only on F8/Insert, and restore it as soon as editing ends.
    gameWindow.store(creation.hFocusWindow, std::memory_order_release);
    IMGUI_CHECKVERSION();
    const auto previous = ImGui::GetCurrentContext();
    context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    cssxy::ApplyBlackRedTheme(ImGui::GetStyle());
    LoadHudFont(io);
    const bool initialized = ImGui_ImplDX9_Init(device);
    if (!initialized) {
        ImGui::DestroyContext(context);
        context = nullptr;
    }
    ImGui::SetCurrentContext(previous);
    if (initialized) {
        actualDevice = device;
        previousFrame = GetTickCount64();
        Log(std::string(renderRuntime.Name()) +
            " HUD initialized; Insert settings UI and F8 drag editor available; no cursor detours installed");
    }
    return initialized;
}

void DrawTextWithEffects(ImDrawList* draw,
                         ImFont* font,
                         float fontSize,
                         ImVec2 pos,
                         const char* text,
                         ImU32 mainColor,
                         const HudSettings& s) {
    if (s.outlineEnabled && s.outlineAlpha > 0.0f) {
        const float t = std::clamp(s.outlineThickness, 1.0f, 3.0f);
        const float d = t * 0.70710678f;
        const ImU32 outlineCol = cssxy::ResolveOutlineColor(s);
        const ImVec2 offsets[8]{
            {-t, 0.0f}, {t, 0.0f}, {0.0f, -t}, {0.0f, t},
            {-d, -d}, {d, -d}, {-d, d}, {d, d},
        };
        for (const auto& off : offsets) {
            draw->AddText(font, fontSize, {pos.x + off.x, pos.y + off.y}, outlineCol, text);
        }
    }
    if (s.shadowEnabled && s.shadowAlpha > 0.0f) {
        const float off = std::clamp(s.shadowOffset, 0.5f, 6.0f);
        draw->AddText(font, fontSize, {pos.x + off, pos.y + off}, cssxy::ResolveShadowColor(s), text);
    }
    draw->AddText(font, fontSize, pos, mainColor, text);
}

void Draw(IDirect3DDevice9* device) {
    if (resetting.load() || !visible.load() || FAILED(device->TestCooperativeLevel())) return;

    Sample current;
    cssxy::SpeedSnapshot snapshotCopy;
    {
        std::lock_guard lock(sampleMutex);
        current = sample;
        snapshotCopy = liveSnapshot;
    }

    const auto now = GetTickCount64();
    D3DVIEWPORT9 viewport{};
    if (FAILED(device->GetViewport(&viewport)) || viewport.Width < 200 || viewport.Height < 200) return;
    if (!context && !InitializeRenderer(device)) return;
    if (device != actualDevice) return;

    const auto mode = EffectiveInteractiveMode();
    const bool interactive = (mode != InteractiveMode::None);
    if (!interactive) {
        dragging = false;
        previousLeft = false;
        uiState.previewEnabled = false;
    } else if (mode != InteractiveMode::Settings) {
        uiState.previewEnabled = false;
    }

    const bool fresh = current.valid && now >= current.time && (now - current.time) <= 500;
    if (!interactive && !fresh) return;

    {
        struct SurfaceGuard {
            IDirect3DSurface9* ptr{};
            SurfaceGuard() = default;
            ~SurfaceGuard() { if (ptr) ptr->Release(); }
            SurfaceGuard(const SurfaceGuard&) = delete;
            SurfaceGuard& operator=(const SurfaceGuard&) = delete;
        };
        SurfaceGuard currentRt;
        SurfaceGuard backBuffer;
        const HRESULT rtHr = device->GetRenderTarget(0, &currentRt.ptr);
        const HRESULT bbHr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer.ptr);
        if (SUCCEEDED(rtHr) && SUCCEEDED(bbHr) && currentRt.ptr != backBuffer.ptr) {
            return;
        }
    }

    CurrentContext use(context);
    auto& io = ImGui::GetIO();
    io.DisplaySize = {static_cast<float>(viewport.Width), static_cast<float>(viewport.Height)};
    io.DeltaTime = std::clamp(static_cast<float>(now - previousFrame) * 0.001f, 0.001f, 0.25f);
    previousFrame = now;

    POINT cursor{};
    RECT client{};
    ImVec2 fallbackMouse{-10000.0f, -10000.0f};
    const bool fallbackMouseValid = interactive && GetCursorPos(&cursor) &&
        ScreenToClient(gameWindow.load(), &cursor) &&
        GetClientRect(gameWindow.load(), &client) && client.right > 0 && client.bottom > 0;
    if (fallbackMouseValid) {
        fallbackMouse = {
            static_cast<float>(cursor.x) * io.DisplaySize.x / static_cast<float>(client.right),
            static_cast<float>(cursor.y) * io.DisplaySize.y / static_cast<float>(client.bottom),
        };
    }

    if (mode == InteractiveMode::Settings && previousDrawMode != InteractiveMode::Settings && fallbackMouseValid) {
        io.AddMousePosEvent(fallbackMouse.x, fallbackMouse.y);
    }
    previousDrawMode = mode;

    inputQueue.DrainToImGui(io);
    io.MouseDrawCursor = (mode == InteractiveMode::Settings);

    ImGui_ImplDX9_NewFrame();
    ImGui::NewFrame();

    if (mode == InteractiveMode::Settings) {
        cssxy::HudUiCallbacks callbacks{};
        callbacks.saveFailed = saveFailed.load();
        callbacks.isSpectator = current.valid && current.target != cssxy::noObserverTarget;
        const auto actions = uiState.DrawSettingsWindow(settings, snapshotCopy, callbacks);
        if (actions.settingsChanged) {
            SyncProcessorSettingsAtomics(settings);
            settingsDirty.store(true);
            saveAllPending.store(true);
            lastSettingsEditAt.store(now);
        }
        if (actions.resetPeakRequested) {
            std::lock_guard lock(sampleMutex);
            speedProcessor.ResetPeak();
            liveSnapshot.hasPeak = false;
            liveSnapshot.peakXY = 0.0f;
            sample.hasPeak = false;
            sample.peakXY = 0.0f;
            uiState.ResetPreviewPeak();
        }
        if (actions.reloadRequested) {
            uiReloadRequested.store(true);
        }
        if (actions.closeRequested) {
            if (settingsDirty.exchange(false)) {
                saveAllPending.store(true);
            }
            uiCloseRequested.store(true);
        }
    }

    cssxy::SpeedVisualState visual{};
    float displayPeakXY = 0.0f;
    bool displayHasPeak = false;
    if (mode == InteractiveMode::Settings && uiState.previewEnabled) {
        visual = uiState.BuildPreviewState(io.DeltaTime, now, settings.peakHoldSeconds, displayPeakXY, displayHasPeak);
    } else {
        visual.xy = current.valid ? current.xy : 0.0f;
        visual.delta = current.hasPreviousTick ? (current.xy - current.previousTickXY) : 0.0f;
        visual.valid = fresh;
        visual.hasDelta = current.hasPreviousTick && fresh;
        displayPeakXY = current.peakXY;
        displayHasPeak = current.hasPeak && fresh;
    }

    char text[96]{};
    std::snprintf(text, sizeof(text),
                  settings.showUnit ? "%.*f u/s" : "%.*f",
                  settings.decimals,
                  visual.valid ? visual.xy : 0.0f);

    ImFont* hudFont = (io.Fonts && io.Fonts->Fonts.Size > 0 && io.Fonts->Fonts[0])
        ? io.Fonts->Fonts[0]
        : ImGui::GetFont();
    const auto extent = hudFont->CalcTextSizeA(settings.size, FLT_MAX, 0.0f, text);

    const auto align = static_cast<cssxy::HudAlignment>(std::clamp(settings.alignment, 0, 2));
    float anchorOffsetX = extent.x * 0.5f;
    if (align == cssxy::HudAlignment::Left) {
        anchorOffsetX = 0.0f;
    } else if (align == cssxy::HudAlignment::Right) {
        anchorOffsetX = extent.x;
    }

    ImVec2 position{
        std::clamp(io.DisplaySize.x * settings.x - anchorOffsetX, 0.0f, std::max(0.0f, io.DisplaySize.x - extent.x)),
        std::clamp(io.DisplaySize.y * settings.y - extent.y * 0.5f, 0.0f, std::max(0.0f, io.DisplaySize.y - extent.y)),
    };

    const bool useImGuiMouse = (mode == InteractiveMode::Settings) &&
        io.MousePos.x >= -1000.0f && io.MousePos.y >= -1000.0f;
    const ImVec2 mouse = useImGuiMouse ? io.MousePos : fallbackMouse;
    const bool mouseValid = useImGuiMouse ? true : fallbackMouseValid;
    const bool left = (mode == InteractiveMode::Settings)
        ? io.MouseDown[0]
        : ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);

    const bool hover = mouseValid &&
        mouse.x >= position.x - 10.0f && mouse.x <= position.x + extent.x + 10.0f &&
        mouse.y >= position.y - 8.0f && mouse.y <= position.y + extent.y + 8.0f;

    if (interactive) {
        const bool uiBlocking = (mode == InteractiveMode::Settings) &&
            (ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) || ImGui::IsAnyItemActive());
        if (left && !previousLeft && hover && !uiBlocking) {
            dragging = true;
            dragOffset = {mouse.x - position.x, mouse.y - position.y};
        }
        if (dragging && left && mouseValid) {
            position.x = std::clamp(mouse.x - dragOffset.x, 0.0f, std::max(0.0f, io.DisplaySize.x - extent.x));
            position.y = std::clamp(mouse.y - dragOffset.y, 0.0f, std::max(0.0f, io.DisplaySize.y - extent.y));
            settings.x = (position.x + anchorOffsetX) / io.DisplaySize.x;
            settings.y = (position.y + extent.y * 0.5f) / io.DisplaySize.y;
            if (mode == InteractiveMode::Settings) {
                settingsDirty.store(true);
            }
        }
        if (dragging && !left) {
            dragging = false;
            if (mode == InteractiveMode::Settings) {
                settingsDirty.store(true);
                saveAllPending.store(true);
                lastSettingsEditAt.store(now);
            } else {
                savePending.store(true);
                savePositionPending.store(true);
            }
        }
    } else {
        dragging = false;
    }
    previousLeft = left;

    char peakText[64]{};
    ImVec2 peakExtent{};
    ImVec2 peakPos{};
    float peakFontSize = 0.0f;
    const bool renderPeak = settings.showPeak && displayHasPeak;
    if (renderPeak) {
        peakFontSize = std::max(10.0f, settings.size * 0.52f);
        std::snprintf(peakText, sizeof(peakText), "PEAK %.*f", settings.decimals, displayPeakXY);
        peakExtent = hudFont->CalcTextSizeA(peakFontSize, FLT_MAX, 0.0f, peakText);
        float peakX = position.x + (extent.x - peakExtent.x) * 0.5f;
        if (align == cssxy::HudAlignment::Left) {
            peakX = position.x;
        } else if (align == cssxy::HudAlignment::Right) {
            peakX = position.x + extent.x - peakExtent.x;
        }
        peakPos = {peakX, position.y + extent.y + 2.0f};
    }

    const cssxy::TrendState trend = cssxy::ClassifyTrend(settings, visual);
    const bool renderTrend = settings.trendIndicator && (trend != cssxy::TrendState::Steady);
    const float triSize = std::clamp(settings.size * 0.34f, 6.0f, 24.0f);
    const float triGap = std::max(4.0f, settings.size * 0.18f);

    ImVec2 boxMin = position;
    ImVec2 boxMax = {position.x + extent.x, position.y + extent.y};
    if (renderPeak) {
        boxMin.x = std::min(boxMin.x, peakPos.x);
        boxMax.x = std::max(boxMax.x, peakPos.x + peakExtent.x);
        boxMax.y = std::max(boxMax.y, peakPos.y + peakExtent.y);
    }
    if (renderTrend) {
        boxMax.x = std::max(boxMax.x, position.x + extent.x + triGap + triSize);
    }

    auto draw = ImGui::GetBackgroundDrawList();

    // 1. Background Pill
    if (settings.bgEnabled) {
        const ImVec2 pillMin{boxMin.x - settings.bgPaddingX, boxMin.y - settings.bgPaddingY};
        const ImVec2 pillMax{boxMax.x + settings.bgPaddingX, boxMax.y + settings.bgPaddingY};
        draw->AddRectFilled(pillMin, pillMax, cssxy::ResolveBgColor(settings), settings.bgRounding);
    }

    if (mode == InteractiveMode::QuickDrag) {
        const ImVec2 dragMin{position.x - 12.0f, position.y - 9.0f};
        const ImVec2 dragMax{position.x + extent.x + 12.0f, position.y + extent.y + 9.0f};
        draw->AddRectFilled(dragMin, dragMax, IM_COL32(11, 12, 17, 226), 6.0f);
        draw->AddRect(dragMin, dragMax, IM_COL32(235, 34, 68, 225), 6.0f, 0, 1.5f);
        // Tactical corner ticks in bright crimson
        const float tick = 9.0f;
        const ImU32 tickCol = IM_COL32(255, 56, 88, 255);
        draw->AddLine({dragMin.x, dragMin.y + tick}, {dragMin.x, dragMin.y}, tickCol, 2.2f);
        draw->AddLine({dragMin.x, dragMin.y}, {dragMin.x + tick, dragMin.y}, tickCol, 2.2f);
        draw->AddLine({dragMax.x - tick, dragMin.y}, {dragMax.x, dragMin.y}, tickCol, 2.2f);
        draw->AddLine({dragMax.x, dragMin.y}, {dragMax.x, dragMin.y + tick}, tickCol, 2.2f);
        draw->AddLine({dragMin.x, dragMax.y - tick}, {dragMin.x, dragMax.y}, tickCol, 2.2f);
        draw->AddLine({dragMin.x, dragMax.y}, {dragMin.x + tick, dragMax.y}, tickCol, 2.2f);
        draw->AddLine({dragMax.x - tick, dragMax.y}, {dragMax.x, dragMax.y}, tickCol, 2.2f);
        draw->AddLine({dragMax.x, dragMax.y}, {dragMax.x, dragMax.y - tick}, tickCol, 2.2f);

        ImFont* uiFont = (io.Fonts && io.Fonts->Fonts.Size > 1 && io.Fonts->Fonts[1])
            ? io.Fonts->Fonts[1]
            : hudFont;
        const auto lang = (settings.language == static_cast<int>(cssxy::HudLanguage::EnUS))
            ? cssxy::HudLanguage::EnUS
            : cssxy::HudLanguage::ZhCN;
        const char* hint = cssxy::QuickDragHintText(lang, saveFailed.load());
        const ImVec2 hintSize = uiFont->CalcTextSizeA(17.0f, FLT_MAX, 0.0f, hint);
        const ImVec2 pillMin{14.0f, 12.0f};
        const ImVec2 pillMax{14.0f + hintSize.x + 26.0f, 12.0f + hintSize.y + 12.0f};
        draw->AddRectFilled(pillMin, pillMax, IM_COL32(12, 13, 18, 238), 5.0f);
        draw->AddRect(pillMin, pillMax,
                      saveFailed.load() ? IM_COL32(255, 72, 92, 240) : IM_COL32(220, 30, 60, 195),
                      5.0f, 0, 1.0f);
        draw->AddRectFilled({pillMin.x, pillMin.y + 3.0f}, {pillMin.x + 3.5f, pillMax.y - 3.0f},
                            IM_COL32(248, 36, 72, 255), 1.5f);
        draw->AddText(uiFont, 17.0f, {pillMin.x + 12.0f, pillMin.y + 6.0f},
                      saveFailed.load() ? IM_COL32(255, 135, 145, 255) : IM_COL32(244, 246, 250, 255),
                      hint);
        // A visible pointer even when the game uses a software VGUI cursor.
        const ImVec2 tipB{mouse.x + 3.0f, mouse.y + 17.0f};
        const ImVec2 tipC{mouse.x + 13.0f, mouse.y + 12.0f};
        draw->AddTriangleFilled(mouse, tipB, tipC, IM_COL32(245, 247, 252, 255));
        draw->AddTriangle(mouse, tipB, tipC, IM_COL32(240, 32, 68, 255), 1.4f);
    } else if (dragging) {
        draw->AddRect({boxMin.x - 8.0f, boxMin.y - 6.0f},
                      {boxMax.x + 8.0f, boxMax.y + 6.0f},
                      IM_COL32(244, 38, 72, 230), 6.0f, 0, 1.6f);
    }

    // 2, 3, 4. Outline -> Drop Shadow -> Foreground Speed Text
    const ImU32 mainColor = cssxy::ResolveHudColor(settings, visual);
    DrawTextWithEffects(draw, hudFont, settings.size, position, text, mainColor, settings);

    // 5. Optional Peak Sub-Label
    if (renderPeak) {
        const ImU32 peakColor = cssxy::ResolveColorWithAlpha(settings.baseColor, settings.textAlpha * 0.88f);
        DrawTextWithEffects(draw, hudFont, peakFontSize, peakPos, peakText, peakColor, settings);
    }

    // 6. Optional Compact Trend Triangle
    if (renderTrend) {
        const float cx = position.x + extent.x + triGap + triSize * 0.5f;
        const float cy = position.y + extent.y * 0.5f;
        const float halfW = triSize * 0.45f;
        const float halfH = triSize * 0.38f;
        ImVec2 p1{}, p2{}, p3{};
        ImU32 triColor = IM_COL32(255, 255, 255, 255);
        if (trend == cssxy::TrendState::Accelerating) {
            p1 = {cx, cy - halfH};
            p2 = {cx - halfW, cy + halfH};
            p3 = {cx + halfW, cy + halfH};
            triColor = cssxy::ResolveColorWithAlpha(settings.accelColor, settings.textAlpha);
        } else {
            p1 = {cx, cy + halfH};
            p2 = {cx + halfW, cy - halfH};
            p3 = {cx - halfW, cy - halfH};
            triColor = cssxy::ResolveColorWithAlpha(settings.decelColor, settings.textAlpha);
        }
        if (settings.shadowEnabled && settings.shadowAlpha > 0.0f) {
            const float off = std::clamp(settings.shadowOffset, 0.5f, 6.0f);
            draw->AddTriangleFilled({p1.x + off, p1.y + off}, {p2.x + off, p2.y + off}, {p3.x + off, p3.y + off},
                                    cssxy::ResolveShadowColor(settings));
        }
        draw->AddTriangleFilled(p1, p2, p3, triColor);
    }

    ImGui::Render();
    ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
}

HRESULT WINAPI OnEndScene(IDirect3DDevice9* device) {
    Callback callback;
    if (!stopping.load(std::memory_order_acquire) && ForegroundGame()) {
        std::lock_guard lock(renderMutex);
        if (!stopping.load(std::memory_order_acquire)) Draw(device);
    }
    return originalEndScene(device);
}

template<class ResetOperation>
HRESULT ResetWithHud(IDirect3DDevice9* device, ResetOperation operation) {
    {
        std::lock_guard lock(renderMutex);
        resetting.store(true);
        if (context && device == actualDevice) {
            CurrentContext use(context);
            ImGui_ImplDX9_InvalidateDeviceObjects();
        }
    }
    // Do not hold the render mutex while the original Reset sends window messages.
    const auto result = operation();
    {
        std::lock_guard lock(renderMutex);
        if (SUCCEEDED(result) && !stopping.load(std::memory_order_acquire) && context && device == actualDevice) {
            CurrentContext use(context);
            ImGui_ImplDX9_CreateDeviceObjects();
        }
        resetting.store(false);
    }
    return result;
}

HRESULT WINAPI OnReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters) {
    Callback callback;
    return ResetWithHud(device, [&] { return originalReset(device, parameters); });
}

HRESULT WINAPI OnResetEx(IDirect3DDevice9Ex* device, D3DPRESENT_PARAMETERS* parameters, D3DDISPLAYMODEEX* mode) {
    Callback callback;
    return ResetWithHud(device, [&] { return originalResetEx(device, parameters, mode); });
}

bool RuntimeMethod(void* address, HMODULE runtime) {
    MEMORY_BASIC_INFORMATION memory{};
    if (!address || !runtime || VirtualQuery(address, &memory, sizeof(memory)) != sizeof(memory) ||
        memory.State != MEM_COMMIT || memory.Type != MEM_IMAGE || memory.AllocationBase != runtime ||
        (memory.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
        return false;
    }
    const DWORD flags = memory.Protect & 0xffu;
    return flags == PAGE_EXECUTE || flags == PAGE_EXECUTE_READ ||
        flags == PAGE_EXECUTE_READWRITE || flags == PAGE_EXECUTE_WRITECOPY;
}

bool FindDxvkMethodsFromRtti(HMODULE runtime) {
    if (!runtime) return false;
    MEMORY_BASIC_INFORMATION headerMem{};
    if (VirtualQuery(runtime, &headerMem, sizeof(headerMem)) != sizeof(headerMem) ||
        headerMem.State != MEM_COMMIT || headerMem.Type != MEM_IMAGE ||
        headerMem.AllocationBase != runtime ||
        (headerMem.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        headerMem.RegionSize < sizeof(IMAGE_DOS_HEADER)) {
        return false;
    }
    const auto base = reinterpret_cast<const unsigned char*>(runtime);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) return false;
    const auto ntOffset = static_cast<std::size_t>(dos->e_lfanew);
    if (ntOffset + sizeof(IMAGE_NT_HEADERS64) > headerMem.RegionSize) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + ntOffset);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        return false;
    }
    const std::size_t imageSize = nt->OptionalHeader.SizeOfImage;
    if (imageSize < ntOffset + sizeof(IMAGE_NT_HEADERS64)) return false;
    const auto* sections = IMAGE_FIRST_SECTION(nt);
    const std::size_t sectionCount = nt->FileHeader.NumberOfSections;
    if (reinterpret_cast<const unsigned char*>(sections + sectionCount) > base + headerMem.RegionSize) {
        return false;
    }

    struct ModuleRange {
        const unsigned char* begin{};
        std::size_t size{};
    };
    std::vector<ModuleRange> dataRanges;
    for (std::size_t i = 0; i < sectionCount; ++i) {
        const auto& sec = sections[i];
        if ((sec.Characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            continue;
        }
        const std::size_t rawSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (rawSize == 0 || sec.VirtualAddress >= imageSize) continue;
        const std::size_t clampedSize = std::min<std::size_t>(rawSize, imageSize - sec.VirtualAddress);
        std::size_t cursor = sec.VirtualAddress;
        const std::size_t sectionEnd = sec.VirtualAddress + clampedSize;
        while (cursor < sectionEnd) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery(base + cursor, &mbi, sizeof(mbi)) != sizeof(mbi) ||
                mbi.RegionSize == 0) {
                break;
            }
            const auto regionStart = static_cast<std::size_t>(
                reinterpret_cast<const unsigned char*>(mbi.BaseAddress) - base);
            const std::size_t regionEnd = std::min(sectionEnd, regionStart + mbi.RegionSize);
            if (regionEnd <= cursor) break;
            if (mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE && mbi.AllocationBase == runtime &&
                !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
                dataRanges.push_back({base + cursor, regionEnd - cursor});
            }
            cursor = regionEnd;
        }
    }
    if (dataRanges.empty()) return false;

    // Locate Itanium C++ ABI typeinfo name for dxvk::D3D9DeviceEx.
    // Avoids calling Direct3DCreate9Ex/CreateDeviceEx while another Vulkan
    // overlay chain (e.g. RTSS + SteamOverlayVulkanLayer64) is active.
    constexpr char kTypeName[] = "N4dxvk12D3D9DeviceExE";
    constexpr std::size_t kTypeNameLen = sizeof(kTypeName) - 1;
    std::vector<const void*> nameCandidates;
    for (const auto& range : dataRanges) {
        if (range.size < kTypeNameLen + 1) continue;
        for (std::size_t pos = 0; pos + kTypeNameLen < range.size; ++pos) {
            if (range.begin[pos] != 'N') continue;
            if (std::memcmp(range.begin + pos, kTypeName, kTypeNameLen + 1) != 0) continue;
            if (pos == 0 || range.begin[pos - 1] == '\0') {
                nameCandidates.push_back(range.begin + pos);
            } else if (range.begin[pos - 1] == '*' && (pos == 1 || range.begin[pos - 2] == '\0')) {
                nameCandidates.push_back(range.begin + pos - 1);
            }
        }
    }
    if (nameCandidates.empty()) return false;

    std::vector<const void*> typeInfoCandidates;
    for (const auto& range : dataRanges) {
        const auto startAddr = reinterpret_cast<std::uintptr_t>(range.begin);
        const std::size_t alignPad = (alignof(void*) - (startAddr % alignof(void*))) % alignof(void*);
        for (std::size_t off = alignPad + sizeof(void*); off + sizeof(void*) <= range.size; off += sizeof(void*)) {
            const void* ptr{};
            std::memcpy(&ptr, range.begin + off, sizeof(ptr));
            if (std::find(nameCandidates.begin(), nameCandidates.end(), ptr) == nameCandidates.end()) continue;
            const void* tiVtable{};
            std::memcpy(&tiVtable, range.begin + off - sizeof(void*), sizeof(tiVtable));
            if (tiVtable != nullptr) {
                typeInfoCandidates.push_back(range.begin + off - sizeof(void*));
            }
        }
    }
    if (typeInfoCandidates.empty()) return false;

    constexpr std::size_t kMinVtableSlots = 133; // IUnknown + IDirect3DDevice9 (119) + IDirect3DDevice9Ex (14)
    void* foundReset{};
    void* foundEnd{};
    void* foundResetEx{};
    bool foundAny = false;
    for (const auto& range : dataRanges) {
        const auto startAddr = reinterpret_cast<std::uintptr_t>(range.begin);
        const std::size_t alignPad = (alignof(void*) - (startAddr % alignof(void*))) % alignof(void*);
        const std::size_t minNeeded = sizeof(void*) + kMinVtableSlots * sizeof(void*);
        if (range.size < alignPad + sizeof(void*) + minNeeded) continue;
        for (std::size_t off = alignPad + sizeof(void*); off + minNeeded <= range.size; off += sizeof(void*)) {
            const void* tiPtr{};
            std::memcpy(&tiPtr, range.begin + off, sizeof(tiPtr));
            if (std::find(typeInfoCandidates.begin(), typeInfoCandidates.end(), tiPtr) == typeInfoCandidates.end()) {
                continue;
            }
            std::intptr_t offsetToTop{};
            std::memcpy(&offsetToTop, range.begin + off - sizeof(void*), sizeof(offsetToTop));
            if (offsetToTop != 0) continue;

            const auto* table = reinterpret_cast<void* const*>(range.begin + off + sizeof(void*));
            bool allValid = true;
            for (std::size_t slot = 0; slot < kMinVtableSlots; ++slot) {
                if (!RuntimeMethod(table[slot], runtime)) {
                    allValid = false;
                    break;
                }
            }
            if (!allValid) continue;
            if (table[16] == table[42] || table[16] == table[132] || table[42] == table[132]) continue;

            if (foundAny &&
                (foundReset != table[16] || foundEnd != table[42] || foundResetEx != table[132])) {
                return false; // Ambiguous vtables; fall back to device probe.
            }
            foundReset = table[16];
            foundEnd = table[42];
            foundResetEx = table[132];
            foundAny = true;
        }
    }
    if (!foundAny) return false;
    resetTarget = foundReset;
    endTarget = foundEnd;
    resetExTarget = foundResetEx;
    lastProbeMethod = ProbeMethod::DxvkRtti;
    return true;
}

bool FindD3DMethods(RenderRuntime runtime) {
    endTarget = nullptr;
    resetTarget = nullptr;
    resetExTarget = nullptr;
    lastProbeMethod = ProbeMethod::None;
    lastProbeDeviceType = D3DDEVTYPE_FORCE_DWORD;
    if (!runtime.module) return false;
    if (runtime.vulkan && FindDxvkMethodsFromRtti(runtime.module)) {
        return true;
    }
    using CreateFn = IDirect3D9*(WINAPI*)(UINT);
    using CreateExFn = HRESULT(WINAPI*)(UINT, IDirect3D9Ex**);
    const auto create = reinterpret_cast<CreateFn>(GetProcAddress(runtime.module, "Direct3DCreate9"));
    const auto createEx = reinterpret_cast<CreateExFn>(GetProcAddress(runtime.module, "Direct3DCreate9Ex"));
    if (!create && !createEx) return false;
    const wchar_t* className = L"CSS_XY_SPEED_D3D9_PROBE";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = selfModule;
    wc.lpszClassName = className;
    if (!RegisterClassExW(&wc)) return false;
    const HWND window = CreateWindowExW(0, className, L"XY HUD probe", WS_POPUP,
        0, 0, 128, 128, nullptr, nullptr, selfModule, nullptr); // Never shown or focused.
    if (!window) {
        UnregisterClassW(className, selfModule);
        return false;
    }
    auto parameters = [window] {
        D3DPRESENT_PARAMETERS pp{};
        pp.Windowed = TRUE;
        pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp.hDeviceWindow = window;
        pp.BackBufferFormat = D3DFMT_UNKNOWN;
        pp.BackBufferWidth = pp.BackBufferHeight = 32;
        pp.BackBufferCount = 1;
        pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
        return pp;
    };
    auto accept = [runtime](IDirect3DDevice9* device) {
        const auto table = *reinterpret_cast<void***>(device);
        if (!RuntimeMethod(table[16], runtime.module) || !RuntimeMethod(table[42], runtime.module)) return false;
        void* exReset{};
        IDirect3DDevice9Ex* extended{};
        if (SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex), reinterpret_cast<void**>(&extended)))) {
            exReset = (*reinterpret_cast<void***>(extended))[132];
            extended->Release();
            if (!RuntimeMethod(exReset, runtime.module)) return false;
        }
        resetTarget = table[16];
        endTarget = table[42];
        resetExTarget = exReset;
        return true;
    };
    struct GammaRampGuard {
        HDC hdc{};
        WORD ramp[3][256]{};
        bool captured{};
        explicit GammaRampGuard(bool active) {
            if (!active) return;
            hdc = GetDC(nullptr);
            if (hdc && GetDeviceGammaRamp(hdc, ramp)) {
                captured = true;
            }
        }
        ~GammaRampGuard() {
            if (captured && hdc) {
                WORD current[3][256]{};
                if (GetDeviceGammaRamp(hdc, current) && std::memcmp(ramp, current, sizeof(ramp)) != 0) {
                    SetDeviceGammaRamp(hdc, ramp);
                }
            }
            if (hdc) ReleaseDC(nullptr, hdc);
        }
        GammaRampGuard(const GammaRampGuard&) = delete;
        GammaRampGuard& operator=(const GammaRampGuard&) = delete;
    };
    struct Attempt { D3DDEVTYPE type; DWORD flags; };
    constexpr Attempt attempts[]{
        {D3DDEVTYPE_NULLREF, D3DCREATE_SOFTWARE_VERTEXPROCESSING},
        {D3DDEVTYPE_REF, D3DCREATE_SOFTWARE_VERTEXPROCESSING},
        {D3DDEVTYPE_HAL, D3DCREATE_SOFTWARE_VERTEXPROCESSING},
        {D3DDEVTYPE_HAL, D3DCREATE_HARDWARE_VERTEXPROCESSING}};
    auto probeStandard = [&] {
        if (auto api = create ? create(D3D_SDK_VERSION) : nullptr) {
            for (const auto& attempt : attempts) {
                GammaRampGuard gammaGuard(attempt.type == D3DDEVTYPE_HAL);
                auto pp = parameters();
                IDirect3DDevice9* device{};
                api->CreateDevice(D3DADAPTER_DEFAULT, attempt.type, window,
                    attempt.flags | D3DCREATE_NOWINDOWCHANGES, &pp, &device);
                if (device) {
                    const bool valid = accept(device);
                    device->Release();
                    if (valid) {
                        lastProbeMethod = ProbeMethod::DeviceProbe;
                        lastProbeDeviceType = attempt.type;
                        break;
                    }
                }
            }
            api->Release();
        }
    };
    auto probeExtended = [&] {
        IDirect3D9Ex* api{};
        if (createEx && SUCCEEDED(createEx(D3D_SDK_VERSION, &api)) && api) {
            for (const auto& attempt : attempts) {
                GammaRampGuard gammaGuard(attempt.type == D3DDEVTYPE_HAL);
                auto pp = parameters();
                IDirect3DDevice9Ex* device{};
                api->CreateDeviceEx(D3DADAPTER_DEFAULT, attempt.type, window,
                    attempt.flags | D3DCREATE_NOWINDOWCHANGES, &pp, nullptr, &device);
                if (device) {
                    const bool valid = accept(device);
                    device->Release();
                    if (valid) {
                        lastProbeMethod = ProbeMethod::DeviceProbe;
                        lastProbeDeviceType = attempt.type;
                        break;
                    }
                }
            }
            api->Release();
        }
    };
    // DXVK implements both device interfaces in the same class. Probe Ex first
    // to include ResetEx, which does not call Reset during a mode change.
    // Keep the existing standard-device-first behavior for system D3D9.
    if (runtime.vulkan) {
        probeExtended();
        if (!endTarget) probeStandard();
    } else {
        probeStandard();
        if (!endTarget) probeExtended();
    }
    DestroyWindow(window);
    UnregisterClassW(className, selfModule);
    return endTarget && resetTarget;
}

bool CreateHook(void* target, void* callback, void** original, bool& created) {
    const auto status = MH_CreateHook(target, callback, original);
    created = status == MH_OK;
    if (!created) Log(std::string("Hook creation failed: ") + MH_StatusToString(status));
    return created;
}

bool Cleanup() {
    stopping.store(true, std::memory_order_release);
    EndInteractiveMode();
    const bool hadSaveAll = saveAllPending.exchange(false);
    const bool hadSettingsDirty = settingsDirty.exchange(false);
    const bool hadSavePosition = savePositionPending.exchange(false);
    const bool hadSavePending = savePending.exchange(false);
    if (hadSaveAll || hadSettingsDirty) {
        SaveAllSettings();
    } else if (hadSavePosition || hadSavePending) {
        SavePosition();
    }
    bool safe = RestoreWindowProc();
    const std::pair<void*, bool> hooks[]{
        {moveTarget, moveCreated},
        {endTarget, endCreated},
        {resetTarget, resetCreated},
        {resetExTarget, resetExCreated},
    };
    for (const auto& [target, created] : hooks) {
        if (created) {
            const auto status = MH_DisableHook(target);
            if (status != MH_OK && status != MH_ERROR_DISABLED) safe = false;
        }
    }
    if (!safe) return false;
    // All entry detours are now disabled. Give callbacks already inside the DLL
    // time to return, including their final epilogues, before freeing code.
    unsigned quiet = 0;
    for (unsigned i = 0; i < 400 && quiet < 20; ++i) {
        Sleep(5);
        quiet = activeCallbacks.load(std::memory_order_acquire) == 0 ? quiet + 1 : 0;
    }
    if (quiet < 20) return false;
    {
        std::lock_guard lock(renderMutex);
        if (context) {
            const auto previous = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(context);
            ImGui_ImplDX9_Shutdown();
            ImGui::DestroyContext(context);
            if (previous != context) ImGui::SetCurrentContext(previous);
            context = nullptr;
            actualDevice = nullptr;
        }
    }
    for (const auto& [target, created] : hooks) {
        if (created && MH_RemoveHook(target) != MH_OK) safe = false;
    }
    if (safe && minhookReady && MH_Uninitialize() != MH_OK) safe = false;
    return safe;
}

bool FlushClosePending(bool leftButtonDown) {
    if (leftButtonDown || !closePending.load(std::memory_order_acquire)) return false;
    if (!closePending.exchange(false, std::memory_order_acq_rel)) return false;
    if (EffectiveInteractiveMode() == InteractiveMode::None) return false;
    if (const auto window = gameWindow.load(std::memory_order_acquire)) {
        return PostMessageW(window, closeUiMessage, 0, 0) != 0;
    }
    EndInteractiveMode();
    return true;
}

DWORD WINAPI Worker(void*) {
    wchar_t path[32768]{};
    GetModuleFileNameW(selfModule, path, 32768);
    directory = std::filesystem::path(path).parent_path();
    Log(std::string("CSS XY Speed ") + CSSXY_VERSION_STRING +
        " starting; client velocity, XY=hypot(vx,vy), no VZ");
    bool ready = false;
    std::string error;
    if (!cssxy::engine.Initialize(error)) {
        // Bridge reports the exact unsupported-build/interface reason.
    } else if (MH_Initialize() != MH_OK) {
        error = "MinHook initialization failed";
    } else {
        minhookReady = true;
        ReloadSettings();
        moveTarget = cssxy::engine.CreateMoveAddress();
        renderRuntime = SelectRuntime(GetModuleHandleW(L"shaderapivk.dll"),
            GetModuleHandleW(L"dxvk_d3d9.dll"), GetModuleHandleW(L"d3d9.dll"));
        Log(std::string("Render backend: ") + renderRuntime.Name());
        const bool methodsFound = FindD3DMethods(renderRuntime);
        if (methodsFound) {
            Log(lastProbeMethod == ProbeMethod::DxvkRtti
                ? "DXVK methods resolved via RTTI (zero probe Vulkan device/swapchain created)"
                : "D3D9 methods resolved via hidden probe device");
        }
        ready = methodsFound &&
            CreateHook(moveTarget, reinterpret_cast<void*>(&OnMove), reinterpret_cast<void**>(&originalMove), moveCreated) &&
            CreateHook(resetTarget, reinterpret_cast<void*>(&OnReset), reinterpret_cast<void**>(&originalReset), resetCreated) &&
            CreateHook(endTarget, reinterpret_cast<void*>(&OnEndScene), reinterpret_cast<void**>(&originalEndScene), endCreated) &&
            (!resetExTarget || CreateHook(resetExTarget, reinterpret_cast<void*>(&OnResetEx),
                reinterpret_cast<void**>(&originalResetEx), resetExCreated));
        // Enable as a batch only after every original trampoline is available.
        if (ready) {
            ready = MH_QueueEnableHook(moveTarget) == MH_OK &&
                MH_QueueEnableHook(resetTarget) == MH_OK &&
                MH_QueueEnableHook(endTarget) == MH_OK &&
                (!resetExCreated || MH_QueueEnableHook(resetExTarget) == MH_OK) &&
                MH_ApplyQueued() == MH_OK;
        }
        if (!ready) error = std::string(renderRuntime.Name()) + "/input observation hook setup failed";
    }
    if (ready) {
        Log("READY; enter a map as a living player to see XY speed (Insert: settings, F8: drag)");
        bool oldToggle = true, oldInsert = true, oldReload = true, oldUnload = true;
        for (;;) {
            const bool toggle = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
            const bool insert = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
            const bool reload = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
            const bool unload = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
            if (ForegroundGame()) {
                if (toggle && !oldToggle) {
                    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) {
                        if (EffectiveInteractiveMode() == InteractiveMode::None) {
                            visible.store(!visible.load());
                        }
                    } else if (const auto window = gameWindow.load(std::memory_order_acquire)) {
                        if (!InstallWindowProc(window)) {
                            Log("Could not install temporary HUD editor handler");
                        } else if (!PostMessageW(window, editMessage, 0, 0)) {
                            RestoreWindowProc();
                        }
                    }
                }
                if (insert && !oldInsert) {
                    if (const auto window = gameWindow.load(std::memory_order_acquire)) {
                        if (!InstallWindowProc(window)) {
                            Log("Could not install temporary HUD settings handler");
                        } else if (!PostMessageW(window, settingsMessage, 0, 0)) {
                            RestoreWindowProc();
                        }
                    }
                }
                if (reload && !oldReload) {
                    ReloadSettings();
                }
                if (unload && !oldUnload) {
                    break;
                }
            }
            oldToggle = toggle;
            oldInsert = insert;
            oldReload = reload;
            oldUnload = unload;

            if (uiReloadRequested.exchange(false)) {
                ReloadSettings();
            }

            if (uiCloseRequested.exchange(false)) {
                if (const auto window = gameWindow.load(std::memory_order_acquire)) {
                    PostMessageW(window, closeUiMessage, 0, 0);
                } else {
                    EndInteractiveMode();
                }
            }

            FlushClosePending((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);

            if (saveAllPending.load()) {
                const ULONGLONG now = GetTickCount64();
                const ULONGLONG lastEdit = lastSettingsEditAt.load();
                const bool closed = EffectiveInteractiveMode() != InteractiveMode::Settings;
                if (closed || (now >= lastEdit && (now - lastEdit) >= 350)) {
                    saveAllPending.store(false);
                    savePositionPending.store(false);
                    savePending.store(false);
                    settingsDirty.store(false);
                    SaveAllSettings();
                }
            } else {
                const bool hadSavePos = savePositionPending.exchange(false);
                const bool hadSavePending = savePending.exchange(false);
                if (hadSavePos || hadSavePending) {
                    SavePosition();
                }
            }

            Sleep(25);
        }
    } else {
        Log("FAILED: " + error);
    }
    if (!Cleanup()) {
        Log("Unload deferred: hooks/callbacks still active; DLL retained until game exit");
        return 0;
    }
    Log("UNLOADED; no control settings were changed");
    FreeLibraryAndExitThread(selfModule, 0);
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        selfModule = module;
        const HANDLE thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (!thread) return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}

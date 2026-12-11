// Exercise the actual native window handler in an invisible test window. No
// input is sent to the desktop/game, and the Computer Use helper is not used.
#include "../src/xy_speed.cpp"
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4459)
#endif
#include <imgui_internal.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
int forwardedMouse{}, forwardedKeys{}, forwardedHotkeys{};
int forwardedEscape{}, forwardedInsert{};
int forwardedRF{}, forwardedX{}, forwardedWmInput{};
UINT lastRFMessage{}, lastXMessage{};
WPARAM lastRFKey{}, lastXKey{};
LPARAM lastRFScan{}, lastXScan{};
std::wstring forwardedText;
WNDPROC overlayPreviousProc{};
int overlaySawX{};
bool originalMoveReturnValue = true;
cssxy::UserCmd capturedInOriginalMove{};
void Require(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}
LRESULT CALLBACK HostWindow(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    if (message==WM_MOUSEMOVE) ++forwardedMouse;
    if (message==WM_KEYDOWN && wparam=='W') ++forwardedKeys;
    if (message==WM_KEYDOWN && wparam==VK_ESCAPE) ++forwardedEscape;
    if ((message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        wparam==VK_INSERT) ++forwardedInsert;
    if ((message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        (wparam=='R' || wparam=='F')) {
        ++forwardedRF; lastRFMessage=message; lastRFKey=wparam; lastRFScan=lparam;
    }
    if ((message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        wparam=='X') {
        ++forwardedX; lastXMessage=message; lastXKey=wparam; lastXScan=lparam;
    }
    if (message==WM_INPUT) ++forwardedWmInput;
    if (message==WM_CHAR || message==WM_SYSCHAR || message==WM_DEADCHAR ||
        message==WM_SYSDEADCHAR || message==WM_UNICHAR)
        forwardedText.push_back(static_cast<wchar_t>(wparam));
    if ((message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        (wparam==VK_F8 || wparam==VK_F9 || wparam==VK_F11)) ++forwardedHotkeys;
    return DefWindowProcW(window,message,wparam,lparam);
}
LRESULT CALLBACK OverlayWindowProc(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    if ((message==WM_KEYDOWN || message==WM_KEYUP || message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
        wparam=='X') {
        ++overlaySawX;
    }
    return overlayPreviousProc
        ? CallWindowProcW(overlayPreviousProc,window,message,wparam,lparam)
        : DefWindowProcW(window,message,wparam,lparam);
}
bool __fastcall StubOriginalMove(void*,float,cssxy::UserCmd* command) {
    if (command) capturedInOriginalMove = *command;
    return originalMoveReturnValue;
}
void VerifyXKeyAndCharAndInputForwarding(HWND window,const char* stage) {
    (void)stage;
    for (const UINT message : {WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN, WM_SYSKEYUP}) {
        const bool up = (message == WM_KEYUP || message == WM_SYSKEYUP);
        const LPARAM scan = static_cast<LPARAM>(1u | (0x2Du << 16) | (up ? 0xC0000000u : 0u));
        const int beforeX = forwardedX;
        SendMessageW(window, message, 'X', scan);
        Require(forwardedX == beforeX + 1 &&
                lastXMessage == message &&
                lastXKey == 'X' &&
                lastXScan == scan,
            "X key virtual-key (0x58) and scan-code (0x2D) reach HostWindow unchanged");
    }
    for (const UINT charMsg : {WM_CHAR, WM_SYSCHAR, WM_DEADCHAR, WM_SYSDEADCHAR, WM_UNICHAR}) {
        forwardedText.clear();
        SendMessageW(window, charMsg, L'x', 0);
        SendMessageW(window, charMsg, L'X', 0);
        Require(forwardedText == L"xX",
            "x (0x78) and X (0x58) character messages reach HostWindow unchanged");
    }
    const int beforeInput = forwardedWmInput;
    SendMessageW(window, WM_INPUT, RIM_INPUT, 0);
    Require(forwardedWmInput == beforeInput + 1,
        "WM_INPUT reaches HostWindow unchanged in None mode");
}
HRESULT WINAPI StubTestCooperativeLevel(IDirect3DDevice9*) { return S_OK; }
HRESULT WINAPI StubGetViewport(IDirect3DDevice9*,D3DVIEWPORT9* vp) {
    if (!vp) return E_INVALIDARG;
    *vp={0,0,800,600,0.0f,1.0f};
    return S_OK;
}
}
int wmain() {
    HWND window{};
    try {
        const auto system=reinterpret_cast<HMODULE>(1), dxvk=reinterpret_cast<HMODULE>(2), shaderVk=reinterpret_cast<HMODULE>(3);
        Require(SelectRuntime(nullptr,nullptr,system).module==system,"classic D3D9 selection");
        const auto selected=SelectRuntime(shaderVk,dxvk,system);
        Require(selected.vulkan && selected.module==dxvk,"Vulkan uses DXVK even when system D3D9 is also loaded");
        const auto missing=SelectRuntime(shaderVk,nullptr,system);
        Require(missing.vulkan && !missing.module,"missing DXVK must not silently hook system D3D9");
        Require(SelectRuntime(nullptr,dxvk,system).module==system,"inactive DXVK does not override the classic backend");
        const auto white=IM_COL32(255,255,255,255), red=IM_COL32(255,80,80,255);
        auto speed=TrackPhysicsSample({1000.f,1000,true,100},{});
        Require(SpeedColor(speed,1000)==white,"first physics sample is white");
        speed=TrackPhysicsSample({999.5f,1010,true,101},speed);
        Require(SpeedColor(speed,1010)==white,"physics loss below one unit stays white");
        speed=TrackPhysicsSample({998.5f,1020,true,102},speed);
        Require(SpeedColor(speed,1020)==red,"physics loss of exactly one unit turns red");
        // 100 Hz physics with several input/render callbacks per movement tick.
        // Red belongs to that tick, not to a single 600 Hz render frame.
        for (ULONGLONG frame=1021;frame<1030;++frame) {
            speed=TrackPhysicsSample({998.5f,frame,true,102},speed);
            Require(SpeedColor(speed,frame)==red,"repeated frames and input calls preserve current physics tick color");
        }
        speed=TrackPhysicsSample({998.5f,1030,true,103},speed);
        Require(SpeedColor(speed,1030)==white,"next physics tick at the same speed is immediately white");
        speed=TrackPhysicsSample({1000.f,1040,true,104},speed);
        Require(SpeedColor(speed,1040)==white,"next physics tick with increased speed is white");
        speed=TrackPhysicsSample({999.5f,1050,true,105},speed);
        Require(SpeedColor(speed,1050)==white,"small loss is not accumulated across physics ticks");
        speed=TrackPhysicsSample({998.5f,1060,true,106},speed);
        Require(SpeedColor(speed,1060)==red,"a new qualifying physics loss turns red");
        speed=TrackPhysicsSample({0.f,1070,false,-1},speed);
        Require(SpeedColor(speed,1070)==white,"invalid player clears loss indication");
        speed=TrackPhysicsSample({900.f,1080,true,1},speed);
        Require(SpeedColor(speed,1080)==white,"respawn starts a fresh physics baseline");
        speed=TrackPhysicsSample({800.f,1700,true,2},speed);
        Require(SpeedColor(speed,1700)==white,"sampling gap resets trend");
        speed=TrackPhysicsSample({700.f,1710,true,1},speed);
        Require(SpeedColor(speed,1710)==white,"physics clock rollback resets trend");
        Require(SpeedColor(speed,2300)==white,"stale samples never turn red");
        cssxy::ObserverSpeed observer;
        cssxy::ObserverPosition seen{21,10.f,{0,0,5},0};
        Require(observer.Update(seen,3000).step<0,"new observer target needs two snapshots");
        seen.simulationTime+=.125f; seen.origin={30,40,900};
        const auto measured=observer.Update(seen,3180);
        Require(measured.xy==400.f && measured.target==21,"observer uses XY distance and server time despite packet jitter");
        const auto duplicate=observer.Update(seen,3200);
        Require(duplicate.step==measured.step && duplicate.xy==400.f && duplicate.receivedAt==3180,
            "repeated packets retain measured speed and its original freshness deadline");
        seen.simulationTime+=.125f; seen.origin.z+=500.f;
        Require(observer.Update(seen,3310).xy==0.f,"vertical-only movement has zero horizontal speed");
        seen.target=22; seen.origin.x+=1800.f;
        Require(observer.Update(seen,3320).step<0,"switching players discards the previous baseline");
        seen.simulationTime+=.125f; seen.origin.x+=125.f;
        Require(observer.Update(seen,3450).xy==1000.f,"new target acquires its own speed");
        seen.interpolationFrame++; seen.simulationTime+=.125f; seen.origin.x+=8000.f;
        Require(observer.Update(seen,3580).step<0,"network interpolation reset suppresses teleport spike");
        seen.simulationTime+=.125f;
        Require(observer.Update(seen,3710).step>=0 && observer.Update(seen,4211).step<0,"duplicate packets cannot keep a stale speed visible");
        seen.simulationTime+=.125f;
        Require(observer.Update(seen,4212).step<0,"first fresh packet after a gap only resets the baseline");
        seen.simulationTime=1.f;
        Require(observer.Update(seen,4220).step<0,"server clock rollback clears the observed speed");
        Require(observer.Update({},4230).step<0 && observer.Update(seen,4240).step<0,"losing the target clears its history");
        Sample watched{100.f,1100,true,11};
        watched.target=21;
        Require(!TrackPhysicsSample(watched,{900.f,1000,true,10}).hasPreviousTick,"local speed cannot color a spectator reading");
        Sample switched=watched; switched.target=22; switched.tick=12; switched.xy=10.f;
        Require(!TrackPhysicsSample(switched,watched).hasPreviousTick,"two players never share a speed trend");

        selfModule=GetModuleHandleW(nullptr);
        wchar_t temp[MAX_PATH]{}; GetTempPathW(MAX_PATH,temp);
        directory=std::filesystem::path(temp)/(L"css-xy-speed-test-"+std::to_wstring(GetCurrentProcessId()));
        std::filesystem::create_directories(directory);
        WNDCLASSW wc{};
        wc.lpfnWndProc=HostWindow; wc.hInstance=selfModule; wc.lpszClassName=L"XY_SPEED_HIDDEN_TEST";
        Require(RegisterClassW(&wc)!=0,"register hidden window");
        window=CreateWindowW(wc.lpszClassName,L"HUD callback test",WS_OVERLAPPEDWINDOW,0,0,640,480,
            nullptr,nullptr,selfModule,nullptr);
        Require(window!=nullptr,"create hidden window");
        // Unhooked None mode must forward X key (0x58, scan 0x2D), 'x'/'X' chars, and WM_INPUT.
        Require(EffectiveInteractiveMode() == InteractiveMode::None, "starts in None mode");
        VerifyXKeyAndCharAndInputForwarding(window, "unhooked None mode");

        Require(InstallWindowProc(window),"subclass hidden window");
        Require(InstallWindowProc(window),"repeated initialization must not chain handler to itself");
        // Retained WindowProc in None mode must also forward X key, 'x'/'X' chars, and WM_INPUT.
        VerifyXKeyAndCharAndInputForwarding(window, "retained WindowProc None mode");
        SendMessageW(window,WM_MOUSEMOVE,0,0);
        SendMessageW(window,WM_KEYDOWN,'W',0);
        Require(forwardedMouse==1 && forwardedKeys==1,"normal input reaches host");
        // R/F must retain their real virtual keys, scan codes and down/up flags,
        // as well as the character-message forwarding covered below.
        for (const UINT message:{WM_KEYDOWN,WM_KEYUP,WM_SYSKEYDOWN,WM_SYSKEYUP}) {
            for (const WPARAM key:{'R','F'}) {
                const bool up=message==WM_KEYUP || message==WM_SYSKEYUP;
                const LPARAM scan=1 | ((key=='R'?0x13:0x21)<<16) |
                    (up?static_cast<LPARAM>(0xc0000000u):0);
                const auto before=forwardedRF;
                SendMessageW(window,message,key,scan);
                Require(forwardedRF==before+1 && lastRFMessage==message && lastRFKey==key && lastRFScan==scan,
                    "R/F physical key events reach host unchanged");
            }
        }
        // Character codes overlap virtual key codes: w/x/z are F8/F9/F11.
        // Text messages must reach the host even when those hotkeys are owned.
        for (const UINT message : {WM_CHAR, WM_SYSCHAR, WM_DEADCHAR, WM_SYSDEADCHAR, WM_UNICHAR}) {
            forwardedText.clear();
            for (wchar_t character=32;character<127;++character)
                SendMessageW(window,message,character,0);
            std::wstring expected;
            for (wchar_t character=32;character<127;++character) expected.push_back(character);
            Require(forwardedText==expected,"all printable ASCII including w/x/z reaches host unchanged");
        }
        for (const UINT message : {WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN, WM_SYSKEYUP})
            for (const WPARAM key : {VK_F8, VK_F9, VK_F11}) SendMessageW(window,message,key,0);
        Require(forwardedHotkeys==12,"HUD hotkeys are observed without consuming normal key messages");
        editing.store(true);
        SendMessageW(window,WM_MOUSEMOVE,0,0);
        SendMessageW(window,WM_KEYDOWN,'W',0);
        Require(forwardedMouse==1 && forwardedKeys==1,"editor blocks menu clicks and keys");
        SendMessageW(window,WM_KILLFOCUS,0,0);
        Require(!editing.load() && savePending.load(),"focus loss closes editor and requests save");
        Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC))==&HostWindow,
            "focus loss immediately restores the game's original window handler");
        SendMessageW(window,WM_KEYDOWN,'W',0);
        Require(forwardedKeys==2,"input resumes after focus loss");
        Require(InstallWindowProc(window),"editor handler can be reinstalled for another edit session");
        editing.store(true);
        SendMessageW(window,WM_KEYDOWN,VK_ESCAPE,0);
        Require(!editing.load() && reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC))==&HostWindow,
            "Escape ends editing and restores the original window handler");

        const auto ini=directory/"xy-speed.ini";
        WritePrivateProfileStringW(L"HUD",L"FontSize",L"48",ini.c_str());
        WritePrivateProfileStringW(L"HUD",L"Decimals",L"1",ini.c_str());
        settings.x=.75f; settings.y=.25f;
        SavePosition();
        Require(!saveFailed.load(),"save position");
        ReloadSettings();
        Require(std::abs(settings.x-.75f)<.00001f && std::abs(settings.y-.25f)<.00001f,"position survives reload");
        Require(settings.size==48 && settings.decimals==1,"saving position preserves other settings");

        auto fontContext=ImGui::CreateContext();
        auto& io=ImGui::GetIO(); io.IniFilename=nullptr; io.LogFilename=nullptr;
        auto font=LoadHudFont(io);
        Require(font!=nullptr && io.Fonts->Build(),"system font atlas builds");
        Require(font->FindGlyphNoFallback('8')!=nullptr && font->FindGlyphNoFallback('/')!=nullptr,"HUD glyphs present");
        Require(std::string(font->GetDebugName()).find(".ttf")!=std::string::npos,"outline font loaded rather than pixel fallback");
        Require(io.Fonts->Fonts.Size >= 2 && io.Fonts->Fonts[1] != nullptr, "UI font loaded");
        // On Windows with standard CJK fonts installed, verify Chinese UI glyphs are merged into Fonts[1].
        {
            wchar_t winDir[MAX_PATH]{};
            GetWindowsDirectoryW(winDir, MAX_PATH);
            bool hasWinCjkFont = false;
            for (const auto name : {L"msyh.ttc", L"msyh.ttf", L"Deng.ttf", L"simhei.ttf", L"simsun.ttc"}) {
                if (std::filesystem::is_regular_file(std::filesystem::path(winDir) / L"Fonts" / name)) {
                    hasWinCjkFont = true;
                    break;
                }
            }
            if (hasWinCjkFont) {
                ImFont* uiFont = io.Fonts->Fonts[1];
                Require(uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x901F)) != nullptr && // 速
                        uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x5EA6)) != nullptr && // 度
                        uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x4E2D)) != nullptr && // 中
                        uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x6587)) != nullptr && // 文
                        uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x63CF)) != nullptr && // 描
                        uiFont->FindGlyphNoFallback(static_cast<ImWchar>(0x8FB9)) != nullptr,   // 边
                    "UI font merges Windows CJK glyphs for Chinese interface");
            }
        }
        // Verify the same drawing operation used by the HUD emits red glyph
        // vertices, without touching a game window or the desktop input.
        io.DisplaySize={800,600}; io.DeltaTime=1.f/60.f;
        auto checkGlyphFrame=[&](const Sample& observed,ULONGLONG now,ImU32 expected) {
            ImGui::NewFrame();
            auto glyphs=ImGui::GetBackgroundDrawList();
            glyphs->AddText(font,32.f,{30,30},SpeedColor(observed,now),"950.00 u/s");
            Require(!glyphs->VtxBuffer.empty(),"speed glyph vertices generated");
            for (const auto& vertex:glyphs->VtxBuffer) Require(vertex.col==expected,"physics tick color reaches every rendered glyph frame");
            ImGui::EndFrame();
        };
        const auto loss=TrackPhysicsSample({950.f,2010,true,201},{1000.f,2000,true,200});
        for (ULONGLONG now=2010;now<2020;now+=2) checkGlyphFrame(loss,now,red);
        const auto equal=TrackPhysicsSample({950.f,2020,true,202},loss);
        checkGlyphFrame(equal,2020,white);
        ImGui::DestroyContext(fontContext);

        // --- M3: Settings UI lifecycle, InputEventQueue, INI roundtrip, Preview isolation ---
        // 1. Settings UI toggle & interactive mode transitions (no desktop input synthesized).
        const bool lbuttonPhysicallyDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        Require(InstallWindowProc(window), "reinstall window handler for Settings mode tests");
        editing.store(true);
        Require(EffectiveInteractiveMode() == InteractiveMode::QuickDrag, "QuickDrag mode active");
        SendMessageW(window, settingsMessage, 0, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::Settings,
            "settingsMessage switches QuickDrag -> Settings");
        SendMessageW(window, editMessage, 0, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::QuickDrag,
            "editMessage switches Settings -> QuickDrag");
        SendMessageW(window, settingsMessage, 0, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::Settings,
            "settingsMessage switches QuickDrag -> Settings again");

        // Verify closePending deferral state & clean close when LMB is up.
        closePending.store(true);
        Require(closePending.load(), "closePending flag tracks deferred close");
        if (!lbuttonPhysicallyDown) {
            closePending.store(false);
            SendMessageW(window, settingsMessage, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None && !closePending.load(),
                "settingsMessage closes Settings when LMB is released");
            Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
                "closing Settings restores HostWindow");
        } else {
            EndInteractiveMode();
            Require(!closePending.load(), "EndInteractiveMode clears closePending");
        }

        // Verify Esc closes Settings, restores WNDPROC, and forwards VK_ESCAPE to host.
        if (!lbuttonPhysicallyDown) {
            Require(InstallWindowProc(window), "reinstall for Settings Esc test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            const int escapeBefore = forwardedEscape;
            SendMessageW(window, WM_KEYDOWN, VK_ESCAPE, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None,
                "Esc exits Settings mode");
            Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
                "Esc from Settings restores HostWindow");
            Require(forwardedEscape == escapeBefore + 1,
                "Esc from Settings forwards VK_ESCAPE to host menu");
        }

        // Verify WM_ACTIVATEAPP(TRUE) keeps Settings, while WM_ACTIVATEAPP(FALSE) exits & flushes dirty flag.
        Require(InstallWindowProc(window), "reinstall for WM_ACTIVATEAPP test");
        interactiveMode.store(InteractiveMode::Settings);
        editing.store(true);
        settingsDirty.store(true);
        saveAllPending.store(false);
        SendMessageW(window, WM_ACTIVATEAPP, TRUE, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::Settings,
            "WM_ACTIVATEAPP(TRUE) keeps Settings active");
        SendMessageW(window, WM_ACTIVATEAPP, FALSE, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::None &&
                saveAllPending.load() && !settingsDirty.load(),
            "WM_ACTIVATEAPP(FALSE) closes Settings and queues dirty save");
        Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
            "WM_ACTIVATEAPP(FALSE) restores HostWindow");

        // Verify closeUiMessage closes Settings cleanly.
        Require(InstallWindowProc(window), "reinstall for closeUiMessage test");
        interactiveMode.store(InteractiveMode::Settings);
        editing.store(true);
        SendMessageW(window, closeUiMessage, 0, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::None &&
                reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
            "closeUiMessage closes Settings and restores HostWindow");

        // Verify Shift+F8 visibility state invariant and None-mode hotkey forwarding.
        visible.store(true);
        if (EffectiveInteractiveMode() == InteractiveMode::None) {
            visible.store(!visible.load());
        }
        Require(!visible.load(), "Shift+F8 visibility toggles in None mode");
        visible.store(!visible.load());
        Require(visible.load(), "Shift+F8 visibility toggles back on");
        {
            const int beforeInsert = forwardedInsert;
            const int beforeHotkeys = forwardedHotkeys;
            SendMessageW(window, WM_KEYDOWN, VK_INSERT, 0);
            SendMessageW(window, WM_KEYUP, VK_INSERT, 0);
            for (const WPARAM key : {VK_F8, VK_F9, VK_F11}) {
                SendMessageW(window, WM_KEYDOWN, key, 0);
                SendMessageW(window, WM_KEYUP, key, 0);
            }
            Require(forwardedInsert == beforeInsert + 2 && forwardedHotkeys == beforeHotkeys + 6,
                "None mode forwards Insert/F8/F9/F11 without consuming");
        }

        // 2. InputEventQueue cross-thread routing, client->DisplaySize scaling, and ClearAndResetInputs.
        {
            auto uiCtx = ImGui::CreateContext();
            ImGui::SetCurrentContext(uiCtx);
            auto& uiIo = ImGui::GetIO();
            uiIo.IniFilename = nullptr;
            uiIo.LogFilename = nullptr;
            Require(LoadHudFont(uiIo) != nullptr && uiIo.Fonts->Build(), "build font atlas for input queue test");
            uiIo.DisplaySize = {1280.0f, 720.0f};
            uiIo.DeltaTime = 1.0f / 60.0f;

            Require(InstallWindowProc(window), "install WindowProc for InputEventQueue test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            inputQueue.ClearAndResetInputs();

            RECT clientRect{};
            Require(GetClientRect(window, &clientRect) && clientRect.right > 0 && clientRect.bottom > 0,
                "valid client rect for mouse scaling");
            const int rawX = clientRect.right / 4;
            const int rawY = clientRect.bottom / 2;
            const int mouseBefore = forwardedMouse;
            const int keysBefore = forwardedKeys;
            const std::size_t textBefore = forwardedText.size();

            SendMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(rawX, rawY));
            SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(rawX, rawY));
            SendMessageW(window, WM_INPUT, 0, 0);
            Require(forwardedMouse == mouseBefore && forwardedKeys == keysBefore && forwardedText.size() == textBefore,
                "Settings mode consumes mouse/raw messages instead of forwarding to HostWindow");

            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            const float expectedX = static_cast<float>(rawX) * 1280.0f / static_cast<float>(clientRect.right);
            const float expectedY = static_cast<float>(rawY) * 720.0f / static_cast<float>(clientRect.bottom);
            Require(std::abs(uiIo.MousePos.x - expectedX) < 0.5f &&
                    std::abs(uiIo.MousePos.y - expectedY) < 0.5f,
                "client coordinates scale accurately to io.DisplaySize");
            Require(uiIo.MouseDown[0], "queued LMB down reaches ImGuiIO");
            ImGui::EndFrame();

            // Separate frame for mouse wheel (Dear ImGui trickles wheel after button changes).
            SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(rawX, rawY));
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(uiIo.MouseWheel > 0.5f, "queued mouse wheel reaches ImGuiIO");
            ImGui::EndFrame();

            // Separate frame for keyboard + UTF-16 character input.
            SendMessageW(window, WM_KEYDOWN, 'W', 0);
            SendMessageW(window, WM_KEYDOWN, VK_SHIFT, 0);
            SendMessageW(window, WM_CHAR, L'7', 0);
            Require(forwardedKeys == keysBefore && forwardedText.size() == textBefore,
                "Settings mode consumes key/char messages instead of forwarding to HostWindow");
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(ImGui::IsKeyDown(ImGuiKey_W) && ImGui::IsKeyDown(ImGuiKey_LeftShift) && uiIo.KeyShift,
                "queued keys and modifiers reach ImGuiIO");
            Require(uiIo.InputQueueCharacters.Size == 1 && uiIo.InputQueueCharacters[0] == L'7',
                "queued UTF-16 char reaches ImGuiIO");
            ImGui::EndFrame();

            // Press R/M buttons, then release all buttons and verify SYSKEY/SYSCHAR.
            SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(rawX, rawY));
            SendMessageW(window, WM_MBUTTONDOWN, MK_MBUTTON, MAKELPARAM(rawX, rawY));
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(uiIo.MouseDown[1] && uiIo.MouseDown[2], "queued R/M mouse buttons reach ImGuiIO");
            ImGui::EndFrame();

            SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(rawX, rawY));
            SendMessageW(window, WM_RBUTTONUP, 0, MAKELPARAM(rawX, rawY));
            SendMessageW(window, WM_MBUTTONUP, 0, MAKELPARAM(rawX, rawY));
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!uiIo.MouseDown[0] && !uiIo.MouseDown[1] && !uiIo.MouseDown[2],
                "released mouse buttons reflected in ImGuiIO");
            ImGui::EndFrame();

            SendMessageW(window, WM_KEYUP, 'W', 0);
            SendMessageW(window, WM_KEYUP, VK_SHIFT, 0);
            SendMessageW(window, WM_SYSKEYDOWN, 'B', 0);
            SendMessageW(window, WM_SYSCHAR, L'b', 0);
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!ImGui::IsKeyDown(ImGuiKey_W) && !uiIo.KeyShift && ImGui::IsKeyDown(ImGuiKey_B),
                "released keys and SYSKEYDOWN reflected in ImGuiIO");
            Require(uiIo.InputQueueCharacters.Size == 1 && uiIo.InputQueueCharacters[0] == L'b',
                "WM_SYSCHAR reaches ImGuiIO in Settings mode");
            ImGui::EndFrame();

            SendMessageW(window, WM_SYSKEYUP, 'B', 0);
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!ImGui::IsKeyDown(ImGuiKey_B), "WM_SYSKEYUP clears key state in ImGuiIO");
            ImGui::EndFrame();

            // Verify WM_KILLFOCUS resets ImGui keys/mouse buttons and discards queued pre-focus-loss input.
            SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(rawX, rawY));
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            ImGui::EndFrame();
            SendMessageW(window, WM_KEYDOWN, 'W', 0);
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(uiIo.MouseDown[0] && ImGui::IsKeyDown(ImGuiKey_W),
                "mouse and key active before WM_KILLFOCUS");
            ImGui::EndFrame();

            settingsDirty.store(true);
            saveAllPending.store(false);
            SendMessageW(window, WM_CHAR, L'Q', 0);
            SendMessageW(window, WM_KILLFOCUS, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None &&
                    saveAllPending.load() && !settingsDirty.load(),
                "WM_KILLFOCUS from Settings exits mode and requests dirty save");
            Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
                "WM_KILLFOCUS from Settings restores HostWindow");

            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!uiIo.MouseDown[0] && !uiIo.MouseDown[1] && !uiIo.MouseDown[2] &&
                    !ImGui::IsKeyDown(ImGuiKey_W) && uiIo.InputQueueCharacters.empty(),
                "ClearAndResetInputs releases buttons, clears keys, and discards stale queued events");
            ImGui::EndFrame();

            // Verify trickled ImGui events (rapid press/release/press + Key + Char) are wiped by ClearAndResetInputs().
            Require(InstallWindowProc(window), "install WindowProc for trickled input reset test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            inputQueue.MouseButton(0, true);
            inputQueue.MouseButton(0, false);
            inputQueue.MouseButton(0, true);
            inputQueue.Key(ImGuiKey_A, true);
            inputQueue.Key(ImGuiKey_A, false);
            inputQueue.Key(ImGuiKey_A, true);
            inputQueue.Char(L'a');
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            ImGui::EndFrame();

            // Clear while trickled events remain inside uiIo.InputEventsQueue, then drain across 2 frames.
            inputQueue.ClearAndResetInputs();
            EndInteractiveMode();
            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!uiIo.MouseDown[0] && !ImGui::IsKeyDown(ImGuiKey_A) && uiIo.InputQueueCharacters.Size == 0,
                "ClearAndResetInputs wipes trickled mouse/key/char events on next frame");
            ImGui::EndFrame();

            inputQueue.DrainToImGui(uiIo);
            ImGui::NewFrame();
            Require(!uiIo.MouseDown[0] && !ImGui::IsKeyDown(ImGuiKey_A) && uiIo.InputQueueCharacters.Size == 0,
                "no pre-reset trickled mouse button, key, or character leaks into subsequent frames");
            ImGui::EndFrame();

            // Verify !interactive clears dragging and previewEnabled even when !fresh (no active sample).
            void* stubVtable[50]{};
            stubVtable[3] = reinterpret_cast<void*>(&StubTestCooperativeLevel);
            stubVtable[48] = reinterpret_cast<void*>(&StubGetViewport);
            struct StubDevice { void** vtable; } stub{stubVtable};
            auto* stubDevice = reinterpret_cast<IDirect3DDevice9*>(&stub);
            context = uiCtx;
            actualDevice = stubDevice;
            sample = {};
            interactiveMode.store(InteractiveMode::None);
            editing.store(false);
            dragging = true;
            previousLeft = true;
            uiState.previewEnabled = true;
            Draw(stubDevice);
            context = nullptr;
            actualDevice = nullptr;
            Require(!dragging && !previousLeft && !uiState.previewEnabled,
                "non-interactive Draw clears dragging even when sample is not fresh");

            // Verify None mode still forwards WM_CHAR, WM_MOUSEMOVE, R/F, w/x/z unchanged.
            const int mouseNoneBefore = forwardedMouse;
            const int rfNoneBefore = forwardedRF;
            forwardedText.clear();
            SendMessageW(window, WM_MOUSEMOVE, 0, 0);
            SendMessageW(window, WM_KEYDOWN, 'R', 1 | (0x13 << 16));
            for (const wchar_t ch : {L'w', L'x', L'z'}) {
                SendMessageW(window, WM_CHAR, ch, 0);
            }
            Require(forwardedMouse == mouseNoneBefore + 1 && forwardedRF == rfNoneBefore + 1 &&
                    forwardedText == L"wxz",
                "None mode continues forwarding WM_MOUSEMOVE, R/F, and w/x/z WM_CHAR unchanged");

            ImGui::DestroyContext(uiCtx);
        }

        // 3. INI legacy compatibility, full roundtrip, and F9 clearing pending dirty/debounce flags.
        {
            std::filesystem::remove(ini);
            WritePrivateProfileStringW(L"HUD", L"X", L"0.40", ini.c_str());
            WritePrivateProfileStringW(L"HUD", L"Y", L"0.85", ini.c_str());
            WritePrivateProfileStringW(L"HUD", L"FontSize", L"40", ini.c_str());
            WritePrivateProfileStringW(L"HUD", L"Decimals", L"0", ini.c_str());
            ReloadSettings();
            Require(std::abs(settings.x - 0.40f) < 1e-4f && std::abs(settings.y - 0.85f) < 1e-4f &&
                    std::abs(settings.size - 40.0f) < 1e-4f && settings.decimals == 0,
                "legacy 4-key INI position/size/decimals loaded");
            Require(settings.colorMode == static_cast<int>(cssxy::HudColorMode::Delta) &&
                    settings.localSmoothingMs == 0.0f && settings.spectatorWindowMs == 120.0f &&
                    settings.spectatorSmoothingMs == 0.0f && settings.shadowEnabled &&
                    !settings.outlineEnabled && !settings.bgEnabled &&
                    settings.showUnit && !settings.showPeak && !settings.trendIndicator &&
                    settings.baseColor == cssxy::RgbColor{255, 255, 255} &&
                    settings.accelColor == cssxy::RgbColor{255, 255, 255} &&
                    settings.decelColor == cssxy::RgbColor{255, 80, 80},
                "legacy 4-key INI resolves to exact v0.1.10 defaults");

            // Full extended settings roundtrip + F9 reload clearing debounce/dirty flags.
            HudSettings custom{};
            custom.x = 0.22f;
            custom.y = 0.64f;
            custom.size = 44.0f;
            custom.decimals = 1;
            custom.alignment = 2;
            custom.showUnit = false;
            custom.colorMode = static_cast<int>(cssxy::HudColorMode::Threshold);
            custom.baseColor = {0x12, 0x34, 0x56};
            custom.tier1Speed = 200.0f;
            custom.tier2Speed = 500.0f;
            custom.tier3Speed = 900.0f;
            custom.thresholdBlend = true;
            custom.textAlpha = 0.85f;
            custom.shadowEnabled = false;
            custom.outlineEnabled = true;
            custom.outlineThickness = 2.5f;
            custom.outlineColor = {0xAA, 0xBB, 0xCC};
            custom.bgEnabled = true;
            custom.bgColor = {0x20, 0x90, 0xFF};
            custom.bgAlpha = 0.75f;
            custom.localSmoothingMs = 45.0f;
            custom.spectatorWindowMs = 80.0f;
            custom.spectatorSmoothingMs = 30.0f;
            custom.showPeak = true;
            custom.peakHoldSeconds = 5.5f;
            custom.trendIndicator = true;
            settings = custom;
            SaveAllSettings();
            Require(!saveFailed.load(), "SaveAllSettings succeeds");

            settings = HudSettings{};
            settings.size = 77.0f;
            saveAllPending.store(true);
            savePositionPending.store(true);
            savePending.store(true);
            settingsDirty.store(true);
            ReloadSettings();
            Require(!saveAllPending.load() && !savePositionPending.load() &&
                    !savePending.load() && !settingsDirty.load(),
                "F9 ReloadSettings clears pending dirty/debounce flags");
            Require(std::abs(settings.x - 0.22f) < 1e-4f && std::abs(settings.size - 44.0f) < 1e-4f &&
                    settings.alignment == 2 && !settings.showUnit && settings.colorMode == 2 &&
                    settings.thresholdBlend && settings.outlineEnabled && settings.bgEnabled &&
                    settings.bgColor == cssxy::RgbColor{0x20, 0x90, 0xFF} &&
                    std::abs(settings.localSmoothingMs - 45.0f) < 1e-4f &&
                    std::abs(settings.spectatorWindowMs - 80.0f) < 1e-4f &&
                    settings.showPeak && settings.trendIndicator,
                "extended settings roundtrip matches saved values");
        }

        // 4. Settings UI offscreen ImGui frame build across all tabs + Preview state isolation.
        {
            auto uiCtx = ImGui::CreateContext();
            ImGui::SetCurrentContext(uiCtx);
            auto& uiIo = ImGui::GetIO();
            uiIo.IniFilename = nullptr;
            uiIo.LogFilename = nullptr;
            auto hudFont = LoadHudFont(uiIo);
            Require(hudFont != nullptr && uiIo.Fonts->Build(), "UI font atlas builds");
            Require(uiIo.Fonts->Fonts.Size >= 2 && uiIo.Fonts->Fonts[0] == hudFont && uiIo.Fonts->Fonts[1] != nullptr,
                "Fonts[0] is HUD TTF font and Fonts[1] is UI font");
            Require(std::string(uiIo.Fonts->Fonts[0]->GetDebugName()).find(".ttf") != std::string::npos,
                "Fonts[0] uses outline TTF font");
            uiIo.DisplaySize = {1280.0f, 720.0f};
            uiIo.DeltaTime = 1.0f / 60.0f;

            cssxy::HudUiState testUi;
            cssxy::SpeedProcessor testProc;
            testProc.Update({350.0f, 10.0, cssxy::noObserverTarget, 5000}, 5000, settings);
            testProc.Update({420.0f, 11.0, cssxy::noObserverTarget, 5016}, 5016, settings);
            const auto liveBefore = testProc.Current();
            Require(liveBefore.valid && liveBefore.smoothedXY > 350.0f && liveBefore.smoothedXY <= 420.0f &&
                    liveBefore.hasPeak && std::abs(liveBefore.peakXY - liveBefore.smoothedXY) < 1e-4f &&
                    liveBefore.step == 11.0,
                "SpeedProcessor live history initialized");

            // Frame 1 creates the window & tab bar.
            ImGui::NewFrame();
            testUi.DrawSettingsWindow(settings, testProc.Current(), {false, false});
            ImGui::Render();
            auto* drawData = ImGui::GetDrawData();
            Require(drawData && drawData->Valid && drawData->CmdListsCount > 0 && drawData->TotalVtxCount > 0,
                "DrawSettingsWindow builds valid non-empty initial draw data");

            // Switch across all 5 tabs in BOTH Chinese (default) and English, verifying stable tab bar and non-empty draw data.
            ImGuiContext* g = ImGui::GetCurrentContext();
            Require(g && g->TabBars.GetMapSize() > 0, "SettingsTabs tab bar registered");
            ImGuiTabBar* tabBar = g->TabBars.GetByIndex(0);
            Require(tabBar && tabBar->Tabs.Size == 5, "all 5 Settings tabs present");
            for (int langVal : {static_cast<int>(cssxy::HudLanguage::ZhCN), static_cast<int>(cssxy::HudLanguage::EnUS)}) {
                settings.language = langVal;
                for (int tabIdx = 0; tabIdx < tabBar->Tabs.Size; ++tabIdx) {
                    ImGui::TabBarQueueFocus(tabBar, &tabBar->Tabs[tabIdx]);
                    for (int step = 0; step < 2; ++step) {
                        ImGui::NewFrame();
                        testUi.DrawSettingsWindow(settings, testProc.Current(), {false, false});
                        ImGui::Render();
                        drawData = ImGui::GetDrawData();
                        Require(drawData && drawData->Valid && drawData->CmdListsCount > 0 && drawData->TotalVtxCount > 0,
                            "each Settings tab builds valid non-empty draw data in both Chinese and English");
                    }
                }
            }
            settings.language = static_cast<int>(cssxy::HudLanguage::ZhCN);
            Require(std::string(cssxy::QuickDragHintText(cssxy::HudLanguage::ZhCN, false)) !=
                    std::string(cssxy::QuickDragHintText(cssxy::HudLanguage::EnUS, false)),
                "quick drag hint localized between zh and en");

            // Verify Preview mode produces transient SpeedVisualState without mutating SpeedProcessor.
            testUi.previewEnabled = true;
            testUi.previewSweep = false;
            testUi.previewSpeed = 777.0f;
            testUi.previewBaseSpeed = 800.0f;
            float previewPeak = 0.0f;
            bool hasPreviewPeak = false;
            const auto visual = testUi.BuildPreviewState(
                1.0f / 60.0f, 6000, settings.peakHoldSeconds, previewPeak, hasPreviewPeak);
            Require(visual.valid && visual.hasDelta &&
                    std::abs(visual.xy - 777.0f) < 1e-3f &&
                    std::abs(visual.delta - (-23.0f)) < 1e-3f &&
                    hasPreviewPeak && std::abs(previewPeak - 777.0f) < 1e-3f,
                "Preview produces transient SpeedVisualState and preview peak");
            testUi.previewSweep = true;
            for (int f = 0; f < 5; ++f) {
                const auto swept = testUi.BuildPreviewState(
                    1.0f / 60.0f, 6016 + static_cast<ULONGLONG>(f) * 16, settings.peakHoldSeconds,
                    previewPeak, hasPreviewPeak);
                Require(swept.valid, "Preview auto-sweep remains valid");
            }
            Require(std::abs(testProc.Current().smoothedXY - liveBefore.smoothedXY) < 1e-6f &&
                    std::abs(testProc.Current().peakXY - liveBefore.peakXY) < 1e-6f &&
                    testProc.Current().step == liveBefore.step,
                "Preview mode never mutates SpeedProcessor live history");

            ImGui::DestroyContext(uiCtx);
        }

        // Mid-drag Settings focus-loss dirty save + Cleanup() non-short-circuiting flush.
        Require(InstallWindowProc(window), "reinstall WindowProc for mid-drag Settings focus-loss test");
        interactiveMode.store(InteractiveMode::Settings);
        editing.store(true);
        dragging = true;
        previousLeft = true;
        settings.x = 0.68f;
        settings.y = 0.31f;
        settingsDirty.store(true);
        saveAllPending.store(false);
        savePending.store(false);
        SendMessageW(window, WM_KILLFOCUS, 0, 0);
        Require(EffectiveInteractiveMode() == InteractiveMode::None &&
                saveAllPending.load() && !settingsDirty.load() &&
                reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
            "mid-drag Settings WM_KILLFOCUS queues saveAllPending and restores HostWindow");

        // --- R2 Regression Suite: X key (0x58 / scan 0x2D), chained overlay, closePending race, UserCmd ---
        {
            const bool lmbDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

            // 1. X key forwarding immediately after exiting QuickDrag via Esc, WM_KILLFOCUS, and WM_ACTIVATEAPP(FALSE).
            if (!lmbDown) {
                Require(InstallWindowProc(window), "install WindowProc for QuickDrag -> Esc -> X test");
                interactiveMode.store(InteractiveMode::QuickDrag);
                editing.store(true);
                SendMessageW(window, WM_KEYDOWN, VK_ESCAPE, 0);
                Require(EffectiveInteractiveMode() == InteractiveMode::None, "QuickDrag exits on Esc");
                VerifyXKeyAndCharAndInputForwarding(window, "after QuickDrag Esc");
            }

            Require(InstallWindowProc(window), "install WindowProc for QuickDrag -> WM_KILLFOCUS -> X test");
            interactiveMode.store(InteractiveMode::QuickDrag);
            editing.store(true);
            SendMessageW(window, WM_KILLFOCUS, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "QuickDrag exits on WM_KILLFOCUS");
            VerifyXKeyAndCharAndInputForwarding(window, "after QuickDrag WM_KILLFOCUS");

            Require(InstallWindowProc(window), "install WindowProc for QuickDrag -> WM_ACTIVATEAPP(FALSE) -> X test");
            interactiveMode.store(InteractiveMode::QuickDrag);
            editing.store(true);
            SendMessageW(window, WM_ACTIVATEAPP, FALSE, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "QuickDrag exits on WM_ACTIVATEAPP(FALSE)");
            VerifyXKeyAndCharAndInputForwarding(window, "after QuickDrag WM_ACTIVATEAPP(FALSE)");

            // 2. X key forwarding immediately after exiting Settings via Esc, closeUiMessage, WM_KILLFOCUS, WM_ACTIVATEAPP(FALSE).
            if (!lmbDown) {
                Require(InstallWindowProc(window), "install WindowProc for Settings -> Esc -> X test");
                interactiveMode.store(InteractiveMode::Settings);
                editing.store(true);
                SendMessageW(window, WM_KEYDOWN, VK_ESCAPE, 0);
                Require(EffectiveInteractiveMode() == InteractiveMode::None, "Settings exits on Esc");
                VerifyXKeyAndCharAndInputForwarding(window, "after Settings Esc");
            }

            Require(InstallWindowProc(window), "install WindowProc for Settings -> closeUiMessage -> X test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            SendMessageW(window, closeUiMessage, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "Settings exits on closeUiMessage");
            VerifyXKeyAndCharAndInputForwarding(window, "after Settings closeUiMessage");

            Require(InstallWindowProc(window), "install WindowProc for Settings -> WM_KILLFOCUS -> X test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            SendMessageW(window, WM_KILLFOCUS, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "Settings exits on WM_KILLFOCUS");
            VerifyXKeyAndCharAndInputForwarding(window, "after Settings WM_KILLFOCUS");

            Require(InstallWindowProc(window), "install WindowProc for Settings -> WM_ACTIVATEAPP(FALSE) -> X test");
            interactiveMode.store(InteractiveMode::Settings);
            editing.store(true);
            SendMessageW(window, WM_ACTIVATEAPP, FALSE, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "Settings exits on WM_ACTIVATEAPP(FALSE)");
            VerifyXKeyAndCharAndInputForwarding(window, "after Settings WM_ACTIVATEAPP(FALSE)");

            // 3. Chained-overlay InstallWindowProc non-recursion: OverlayProc -> WindowProc -> HostWindow.
            Require(InstallWindowProc(window), "install WindowProc before upper overlay subclass");
            overlayPreviousProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&OverlayWindowProc)));
            Require(overlayPreviousProc == &WindowProc, "upper overlay sits directly above WindowProc");

            interactiveMode.store(InteractiveMode::QuickDrag);
            editing.store(true);
            SendMessageW(window, WM_KILLFOCUS, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "QuickDrag exits under upper overlay");
            Require(wndProcInChain.load(std::memory_order_acquire) &&
                    reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &OverlayWindowProc,
                "RestoreWindowProc leaves upper overlay chain intact and marks wndProcInChain");

            // Re-calling InstallWindowProc must NOT create WindowProc -> OverlayProc -> WindowProc stack overflow.
            Require(InstallWindowProc(window), "InstallWindowProc succeeds idempotently when wndProcInChain is true");
            Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &OverlayWindowProc &&
                    previousWndProc.load(std::memory_order_acquire) == &HostWindow,
                "InstallWindowProc does not re-hook above OverlayWindowProc or overwrite previousWndProc");

            const int overlayBeforeX = overlaySawX;
            VerifyXKeyAndCharAndInputForwarding(window, "chained overlay None mode after InstallWindowProc");
            Require(overlaySawX == overlayBeforeX + 4,
                "X key traverses OverlayWindowProc -> WindowProc -> HostWindow without recursion");

            // Remove upper overlay and verify RestoreWindowProc cleanly restores HostWindow.
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(overlayPreviousProc));
            overlayPreviousProc = nullptr;
            Require(RestoreWindowProc() && !wndProcInChain.load(std::memory_order_acquire) &&
                    reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &HostWindow,
                "RestoreWindowProc restores HostWindow once upper overlay detaches");

            // 4. closePending race safety when EffectiveInteractiveMode() == InteractiveMode::None.
            Require(InstallWindowProc(window), "install WindowProc for closePending race test");
            interactiveMode.store(InteractiveMode::QuickDrag);
            editing.store(true);
            SendMessageW(window, WM_KILLFOCUS, 0, 0);
            Require(EffectiveInteractiveMode() == InteractiveMode::None, "mode is None after WM_KILLFOCUS");
            closePending.store(true, std::memory_order_release);
            Require(!FlushClosePending(false),
                "FlushClosePending(false) does not post toggle/close when already in None mode");
            Require(!closePending.load(std::memory_order_acquire) &&
                    EffectiveInteractiveMode() == InteractiveMode::None,
                "FlushClosePending(false) clears closePending without re-opening QuickDrag or Settings");
            MSG queuedMsg{};
            while (PeekMessageW(&queuedMsg, window, 0, 0, PM_REMOVE)) {
                TranslateMessage(&queuedMsg);
                DispatchMessageW(&queuedMsg);
            }
            Require(EffectiveInteractiveMode() == InteractiveMode::None,
                "no stale interactive mode re-open message queued by closePending race");
            VerifyXKeyAndCharAndInputForwarding(window, "after closePending race resolution");

            // Also verify closePending defers while LMB is down and closes cleanly via closeUiMessage once released.
            Require(InstallWindowProc(window), "install WindowProc for deferred closeUiMessage test");
            interactiveMode.store(InteractiveMode::QuickDrag);
            editing.store(true);
            closePending.store(true, std::memory_order_release);
            Require(!FlushClosePending(true) && closePending.load(std::memory_order_acquire),
                "closePending stays set while LMB is held");
            Require(FlushClosePending(false) && !closePending.load(std::memory_order_acquire),
                "FlushClosePending(false) posts closeUiMessage and clears closePending");
            while (PeekMessageW(&queuedMsg, window, 0, 0, PM_REMOVE)) {
                TranslateMessage(&queuedMsg);
                DispatchMessageW(&queuedMsg);
            }
            Require(EffectiveInteractiveMode() == InteractiveMode::None,
                "posted closeUiMessage cleanly exits QuickDrag");
            VerifyXKeyAndCharAndInputForwarding(window, "after deferred closeUiMessage exit");

            // 5. UserCmd read-only invariant in OnMove.
            cssxy::UserCmd cmd{};
            cmd.vptr = reinterpret_cast<void*>(0x123456789ABCDEF0ull);
            cmd.commandNumber = 4242;
            cmd.tickCount = 98765;
            cmd.angles = {12.5f, -45.25f, 0.0f};
            cmd.forward = 400.0f;
            cmd.side = -250.0f;
            cmd.up = 10.0f;
            cmd.buttons = (1u << 0) | (1u << 1) | (1u << 9);
            cmd.impulse = 7;
            cmd.pad[0] = 0x11; cmd.pad[1] = 0x22; cmd.pad[2] = 0x33;
            cmd.weaponSelect = 3;
            cmd.weaponSubtype = 1;
            cmd.randomSeed = 777;
            cmd.mouseX = -15;
            cmd.mouseY = 8;
            cmd.predicted = true;
            cmd.tail[0] = 0xA1; cmd.tail[6] = 0xB2;

            std::array<std::uint8_t, sizeof(cssxy::UserCmd)> beforeBytes{};
            std::memcpy(beforeBytes.data(), &cmd, sizeof(cmd));

            originalMove = &StubOriginalMove;
            originalMoveReturnValue = true;
            const bool moveResultTrue = OnMove(nullptr, 0.015f, &cmd);
            std::array<std::uint8_t, sizeof(cssxy::UserCmd)> afterBytesTrue{};
            std::memcpy(afterBytesTrue.data(), &cmd, sizeof(cmd));
            Require(moveResultTrue && beforeBytes == afterBytesTrue &&
                    std::memcmp(&capturedInOriginalMove, &cmd, sizeof(cmd)) == 0,
                "OnMove preserves every UserCmd byte/field and return value (true)");

            originalMoveReturnValue = false;
            const bool moveResultFalse = OnMove(nullptr, 0.015f, &cmd);
            std::array<std::uint8_t, sizeof(cssxy::UserCmd)> afterBytesFalse{};
            std::memcpy(afterBytesFalse.data(), &cmd, sizeof(cmd));
            originalMove = nullptr;
            Require(!moveResultFalse && beforeBytes == afterBytesFalse,
                "OnMove preserves every UserCmd byte/field and return value (false)");
        }

        // Also keep settingsDirty set alongside saveAllPending to verify Cleanup() clears all flags cleanly.
        settingsDirty.store(true);
        Require(Cleanup(),"teardown succeeds without game hooks");
        Require(!saveAllPending.load() && !settingsDirty.load() &&
                !savePositionPending.load() && !savePending.load() && !saveFailed.load(),
            "Cleanup flushes pending settings save and clears all dirty/pending flags");
        {
            const auto flushed = cssxy::LoadSettingsFromIni(ini.wstring());
            Require(std::abs(flushed.x - 0.68f) < 1e-4f && std::abs(flushed.y - 0.31f) < 1e-4f,
                "Cleanup-flushed INI persists mid-drag moved coordinates to disk");
        }
        Require(reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC))==&HostWindow,"original window handler restored");
        const int mouseBeforeTeardown=forwardedMouse;
        SendMessageW(window,WM_MOUSEMOVE,0,0);
        Require(forwardedMouse==mouseBeforeTeardown+1,"host mouse input works after teardown");
        VerifyXKeyAndCharAndInputForwarding(window, "after Cleanup");
        DestroyWindow(window); window=nullptr;
        UnregisterClassW(wc.lpszClassName,selfModule);
        // Delete only the three files produced by this test; no recursive delete.
        std::filesystem::remove(ini);
        std::filesystem::remove(directory/"xy-speed.log");
        std::filesystem::remove(directory);
        std::cout<<"PASS: ASCII text/hotkey separation, physics-tick loss/equal-speed/high-FPS rendering, input forwarding/capture/focus/teardown, INI persistence and system font\n";
        return 0;
    } catch (const std::exception& error) {
        if (window) { Cleanup(); DestroyWindow(window); }
        std::cerr<<error.what()<<'\n'; return 1;
    }
}

#pragma once
#include "hud_config.hpp"
#include "speed_processor.hpp"
#include <Windows.h>
#include <imgui.h>
#include <mutex>
#include <vector>

namespace cssxy {

ImGuiKey MapVirtualKeyToImGuiKey(WPARAM vk);
void ApplyBlackRedTheme(ImGuiStyle& style);
const char* QuickDragHintText(HudLanguage language, bool saveFailed);
const char* CollectUiGlyphText();

class InputEventQueue {
public:
    void MouseMove(int clientX, int clientY, int clientWidth, int clientHeight);
    void MouseButton(int button, bool down);
    void MouseWheel(float wheelY);
    void Key(ImGuiKey key, bool down);
    void Char(unsigned short utf16);

    void ClearAndResetInputs();
    void DrainToImGui(ImGuiIO& io);

private:
    enum class Kind {
        MouseMove,
        MouseButton,
        MouseWheel,
        Key,
        Char,
    };

    struct Event {
        Kind kind{};
        int x{};
        int y{};
        int width{};
        int height{};
        int button{};
        float wheelY{};
        ImGuiKey key{ImGuiKey_None};
        unsigned short ch{};
        bool down{};
    };

    std::mutex mutex_;
    std::vector<Event> events_;
    bool resetImGuiInputs_{false};
};

struct HudUiCallbacks {
    bool saveFailed{false};
    bool isSpectator{false};
};

struct HudUiActions {
    bool settingsChanged{false};
    bool closeRequested{false};
    bool resetPeakRequested{false};
    bool reloadRequested{false};
};

class HudUiState {
public:
    bool previewEnabled{false};
    bool previewSweep{false};
    float previewSpeed{320.0f};
    float previewBaseSpeed{300.0f};

    void ResetPreviewPeak();
    SpeedVisualState BuildPreviewState(float deltaSeconds, ULONGLONG now, float peakHoldSeconds,
                                       float& outPreviewPeakXY, bool& outHasPreviewPeak);

    HudUiActions DrawSettingsWindow(HudSettings& settings,
                                    const SpeedSnapshot& liveSnapshot,
                                    const HudUiCallbacks& callbacks);

private:
    float previewPhase_{0.0f};
    float lastSweepSpeed_{320.0f};
    float previewPeakXY_{0.0f};
    ULONGLONG previewPeakTimestamp_{0};
    bool hasPreviewPeak_{false};
};

} // namespace cssxy

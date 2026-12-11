#include "hud_ui.hpp"
#include "hud_style.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

#ifndef CSSXY_VERSION_STRING
#define CSSXY_VERSION_STRING "0.2.3"
#endif

namespace cssxy {
namespace {

struct UiText {
    const char* windowTitle;
    const char* previewFmt;
    const char* liveFmt;
    const char* modeSpectator;
    const char* modeLocal;
    const char* liveWaiting;
    const char* saveFailed;
    const char* presetsLabel;

    const char* tabGeneral;
    const char* anchorX;
    const char* anchorY;
    const char* quickPositions;
    const char* posBottomCenter;
    const char* posSubCrosshair;
    const char* posTopLeft;
    const char* posCenterX;
    const char* fontSize;
    const char* decimals;
    const char* alignment;
    const char* alignCenter;
    const char* alignLeft;
    const char* alignRight;
    const char* showUnit;

    const char* tabColors;
    const char* colorMode;
    const char* modeSolid;
    const char* modeDelta;
    const char* modeThreshold;
    const char* textOpacity;
    const char* baseColor;
    const char* accelColor;
    const char* decelColor;
    const char* accelThreshold;
    const char* decelThreshold;
    const char* thresholdBlend;
    const char* tier1Speed;
    const char* tier1Color;
    const char* tier2Speed;
    const char* tier2Color;
    const char* tier3Speed;
    const char* tier3Color;

    const char* tabVisuals;
    const char* dropShadow;
    const char* shadowOffset;
    const char* shadowAlpha;
    const char* shadowColor;
    const char* outline8Way;
    const char* outlineThickness;
    const char* outlineAlpha;
    const char* outlineColor;
    const char* bgPill;
    const char* bgColor;
    const char* bgAlpha;
    const char* bgPaddingX;
    const char* bgPaddingY;
    const char* bgRounding;

    const char* tabSmoothing;
    const char* smoothingHelp;
    const char* localSmoothing;
    const char* spectatorWindow;
    const char* spectatorSmoothing;
    const char* respPresets;
    const char* respLegacy;
    const char* respCrisp;
    const char* respSmooth;
    const char* respCinematic;

    const char* tabExtras;
    const char* showPeak;
    const char* peakHold;
    const char* peakHoldFmt;
    const char* resetPeak;
    const char* trendIndicator;
    const char* previewHeader;
    const char* enablePreview;
    const char* autoSweep;
    const char* previewSpeed;
    const char* deltaBaseline;

    const char* footerTip;
    const char* reloadIni;
    const char* resetDefaults;
    const char* closeBtn;

    const char* quickDragHint;
    const char* quickDragSaveFailed;

    const char* badgePreview;
    const char* badgeWaiting;
    const char* secPosition;
    const char* secTypography;
    const char* secColorCore;
    const char* secColorDetail;
    const char* secShadow;
    const char* secOutline;
    const char* secBackground;
    const char* secResponse;
    const char* secExtras;
    const char* secPreview;
};

constexpr UiText kTextZh{
    "CSS XY 速度设置 v" CSSXY_VERSION_STRING "###CSSXYSpeedSettings",
    "临时预览（不影响真实记录）",
    "实时追踪",
    "观战",
    "本地",
    "等待角色速度（可在「扩展与预览」开启预览测试）",
    "保存失败 - 请检查 xy-speed.ini 写入权限",
    "外观预设",

    "常规###TabGeneral",
    "水平位置 X###AnchorX",
    "垂直位置 Y###AnchorY",
    "快捷位置：",
    "底部居中###PosBottomCenter",
    "准星下方###PosSubCrosshair",
    "左上角###PosTopLeft",
    "水平居中###PosCenterX",
    "字号###FontSize",
    "小数位数###Decimals",
    "对齐方式###Alignment",
    "居中",
    "左对齐",
    "右对齐",
    "显示单位 (u/s)###ShowUnit",

    "配色###TabColors",
    "着色模式###ColorMode",
    "纯色 (Solid)",
    "加减速变色 (Delta)",
    "速度阈值分档 (Threshold)",
    "文字不透明度###TextAlpha",
    "基础 / 平速颜色###BaseColor",
    "加速颜色###AccelColor",
    "减速颜色###DecelColor",
    "加速阈值###AccelThreshold",
    "减速阈值###DecelThreshold",
    "档位间平滑渐变###ThresholdBlend",
    "1 档速度###Tier1Speed",
    "1 档颜色###Tier1Color",
    "2 档速度###Tier2Speed",
    "2 档颜色###Tier2Color",
    "3 档速度###Tier3Speed",
    "3 档颜色###Tier3Color",

    "视觉###TabVisuals",
    "投影阴影###ShadowEnabled",
    "阴影偏移###ShadowOffset",
    "阴影透明度###ShadowAlpha",
    "阴影颜色###ShadowColor",
    "8 方向描边###OutlineEnabled",
    "描边粗细###OutlineThickness",
    "描边透明度###OutlineAlpha",
    "描边颜色###OutlineColor",
    "背景胶囊条###BgEnabled",
    "背景颜色###BgColor",
    "背景透明度###BgAlpha",
    "水平内边距###BgPaddingX",
    "垂直内边距###BgPaddingY",
    "圆角半径###BgRounding",

    "实时与平滑###TabSmoothing",
    "数值越小越跟手，数值越大越平稳抗抖。原版默认：本地 0 ms，观战窗口 120 ms，观战平滑 0 ms。",
    "本地平滑 (ms)###LocalSmooth",
    "观战采样窗口 (ms)###SpecWindow",
    "观战平滑 (ms)###SpecSmooth",
    "响应手感预设：",
    "原版原始###RespLegacy",
    "跟手 (25/60ms)###RespCrisp",
    "顺滑 (80ms)###RespSmooth",
    "录屏电影感 (160ms)###RespCinematic",

    "扩展与预览###TabExtras",
    "显示峰值速度###ShowPeak",
    "峰值保持 (秒, 0=常驻)###PeakHold",
    "%.1f 秒",
    "重置峰值###ResetPeak",
    "加减速三角指示###TrendIndicator",
    "关闭设置窗口后自动停用，不污染真实速度与峰值。",
    "开启预览速度###PreviewEnabled",
    "自动扫速演示###PreviewSweep",
    "预览速度###PreviewSpeed",
    "对比基准速度###PreviewBase",

    "拖动画面上的速度文字即可调位置  ·  Insert / Esc 关闭",
    "重载配置 (F9)###ReloadIni",
    "恢复默认###ResetDefaults",
    "关闭###CloseBtn",

    "拖动速度文字调整位置 | 松开自动保存 | F8 / Esc：完成",
    "位置保存失败 - 请检查 xy-speed.ini 写入权限",

    "预览",
    "待机",
    "位置与锚点",
    "文字与格式",
    "核心配色",
    "状态与档位参数",
    "投影阴影",
    "外轮廓描边",
    "背景胶囊底板",
    "响应与平滑窗口",
    "峰值与趋势指示",
    "实时预览沙盒",
};

constexpr UiText kTextEn{
    "CSS XY Speed Settings v" CSSXY_VERSION_STRING "###CSSXYSpeedSettings",
    "Transient preview (live history untouched)",
    "Live telemetry",
    "SPEC",
    "LOCAL",
    "Waiting for velocity (enable Preview in Extras tab)",
    "Save failed - check xy-speed.ini write permissions",
    "STYLE PRESETS",

    "General###TabGeneral",
    "Anchor X###AnchorX",
    "Anchor Y###AnchorY",
    "Quick Positions:",
    "Bottom Center###PosBottomCenter",
    "Sub-Crosshair###PosSubCrosshair",
    "Top Left###PosTopLeft",
    "Center X###PosCenterX",
    "Font Size###FontSize",
    "Decimals###Decimals",
    "Alignment###Alignment",
    "Center",
    "Left",
    "Right",
    "Show Unit (u/s)###ShowUnit",

    "Colors###TabColors",
    "Color Mode###ColorMode",
    "Solid",
    "Delta (Accel / Decel)",
    "Threshold (Speed Tiers)",
    "Text Opacity###TextAlpha",
    "Base / Steady Color###BaseColor",
    "Accel Color###AccelColor",
    "Decel Color###DecelColor",
    "Accel Threshold###AccelThreshold",
    "Decel Threshold###DecelThreshold",
    "Smooth Blend Between Tiers###ThresholdBlend",
    "Tier 1 Speed###Tier1Speed",
    "Tier 1 Color###Tier1Color",
    "Tier 2 Speed###Tier2Speed",
    "Tier 2 Color###Tier2Color",
    "Tier 3 Speed###Tier3Speed",
    "Tier 3 Color###Tier3Color",

    "Visuals###TabVisuals",
    "Drop Shadow###ShadowEnabled",
    "Shadow Offset###ShadowOffset",
    "Shadow Alpha###ShadowAlpha",
    "Shadow Color###ShadowColor",
    "8-Way Outline###OutlineEnabled",
    "Outline Thickness###OutlineThickness",
    "Outline Alpha###OutlineAlpha",
    "Outline Color###OutlineColor",
    "Background Pill###BgEnabled",
    "Bg Color###BgColor",
    "Bg Alpha###BgAlpha",
    "Bg Padding X###BgPaddingX",
    "Bg Padding Y###BgPaddingY",
    "Bg Rounding###BgRounding",

    "Smoothing###TabSmoothing",
    "Lower values feel snappier; higher values reduce jitter. Legacy defaults: Local=0ms, SpecWin=120ms, SpecEMA=0ms.",
    "Local Smoothing (ms)###LocalSmooth",
    "Spectator Window (ms)###SpecWindow",
    "Spectator Smoothing (ms)###SpecSmooth",
    "Responsiveness Presets:",
    "Legacy Raw###RespLegacy",
    "Crisp (25ms / 60ms)###RespCrisp",
    "Smooth (80ms)###RespSmooth",
    "Cinematic (160ms)###RespCinematic",

    "Extras & Preview###TabExtras",
    "Show Peak Speed###ShowPeak",
    "Peak Hold (s, 0=sticky)###PeakHold",
    "%.1f s",
    "Reset Peak###ResetPeak",
    "Trend Indicator Triangle###TrendIndicator",
    "Auto-disables when closed; never alters live speed or peak history.",
    "Enable Preview Speed###PreviewEnabled",
    "Auto-Sweep Speed###PreviewSweep",
    "Preview Speed###PreviewSpeed",
    "Delta Baseline###PreviewBase",

    "Drag speed text directly on screen  ·  Insert / Esc: close",
    "Reload INI (F9)###ReloadIni",
    "Reset Defaults###ResetDefaults",
    "Close###CloseBtn",

    "Drag speed text | Release to save | F8 / Esc: done",
    "Position save failed - check xy-speed.ini permissions",

    "PREVIEW",
    "IDLE",
    "POSITION & ANCHOR",
    "TYPOGRAPHY & FORMAT",
    "CORE PALETTE",
    "STATE & TIER PARAMETERS",
    "DROP SHADOW",
    "8-WAY OUTLINE",
    "BACKGROUND PILL",
    "RESPONSIVENESS & SMOOTHING",
    "PEAK & TREND INDICATORS",
    "LIVE PREVIEW SANDBOX",
};

const UiText& TextFor(HudLanguage lang) {
    return (lang == HudLanguage::EnUS) ? kTextEn : kTextZh;
}

bool SegmentedLangButton(const char* label, bool active) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 3.0f));
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.86f, 0.12f, 0.24f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.18f, 0.30f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.75f, 0.09f, 0.20f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.00f, 0.32f, 0.42f, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.00f, 1.00f, 1.00f, 1.00f));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.08f, 0.11f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.10f, 0.14f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.38f, 0.12f, 0.18f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.24f, 0.14f, 0.18f, 0.65f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.65f, 0.72f, 1.00f));
    }
    const bool clicked = ImGui::Button(label);
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(2);
    return clicked;
}

void DrawSectionHeader(const char* label) {
    ImGui::Spacing();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float lineH = ImGui::GetTextLineHeight();
    auto* dl = ImGui::GetWindowDrawList();

    // Glowing crimson left accent pill
    dl->AddRectFilled(
        ImVec2(pos.x, pos.y + 2.0f),
        ImVec2(pos.x + 3.0f, pos.y + lineH - 1.0f),
        IM_COL32(238, 34, 68, 255),
        1.5f);

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 10.0f, pos.y));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.95f, 0.98f, 0.96f));
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();

    const float textW = ImGui::CalcTextSize(label).x;
    const float lineStartX = pos.x + 18.0f + textW;
    const float lineEndX = pos.x + avail;
    if (lineEndX > lineStartX + 12.0f) {
        const float midY = pos.y + lineH * 0.52f;
        dl->AddRectFilledMultiColor(
            ImVec2(lineStartX, midY),
            ImVec2(lineEndX, midY + 1.0f),
            IM_COL32(220, 30, 60, 120),
            IM_COL32(60, 28, 36, 20),
            IM_COL32(60, 28, 36, 20),
            IM_COL32(220, 30, 60, 120));
    }
    ImGui::Spacing();
}

bool PresetSwatchButton(int index, const char* label) {
    ImGui::PushID(index);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11.0f, 7.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.095f, 0.100f, 0.130f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.085f, 0.125f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.45f, 0.10f, 0.17f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.26f, 0.14f, 0.18f, 0.80f));

    const bool clicked = ImGui::Button(label);
    const ImVec2 rMin = ImGui::GetItemRectMin();
    const ImVec2 rMax = ImGui::GetItemRectMax();
    const bool hovered = ImGui::IsItemHovered();

    ImU32 swatches[3]{};
    int swatchCount = 2;
    switch (static_cast<HudPreset>(index)) {
    case HudPreset::ClassicLegacy:
        swatches[0] = IM_COL32(245, 245, 245, 240);
        swatches[1] = IM_COL32(255, 76, 86, 255);
        swatchCount = 2;
        break;
    case HudPreset::AccelDecel:
        swatches[0] = IM_COL32(74, 222, 128, 255);
        swatches[1] = IM_COL32(245, 245, 245, 235);
        swatches[2] = IM_COL32(255, 82, 82, 255);
        swatchCount = 3;
        break;
    case HudPreset::SpeedTiers:
        swatches[0] = IM_COL32(92, 225, 230, 255);
        swatches[1] = IM_COL32(124, 255, 107, 255);
        swatches[2] = IM_COL32(255, 184, 77, 255);
        swatchCount = 3;
        break;
    case HudPreset::MinimalRecording:
        swatches[0] = IM_COL32(240, 242, 246, 230);
        swatches[1] = IM_COL32(140, 146, 160, 200);
        swatchCount = 2;
        break;
    case HudPreset::HighContrastBroadcast:
    default:
        swatches[0] = IM_COL32(92, 225, 230, 255);
        swatches[1] = IM_COL32(20, 26, 38, 255);
        swatches[2] = IM_COL32(255, 90, 90, 255);
        swatchCount = 3;
        break;
    }

    auto* dl = ImGui::GetWindowDrawList();
    if (hovered) {
        dl->AddRect(rMin, rMax, IM_COL32(244, 42, 75, 220), 5.0f, 0, 1.2f);
    }
    const float insetX = 6.0f;
    const float barY0 = rMax.y - 2.6f;
    const float barY1 = rMax.y - 0.6f;
    const float totalW = std::max(6.0f, (rMax.x - rMin.x) - insetX * 2.0f);
    const float segW = totalW / static_cast<float>(swatchCount);
    for (int s = 0; s < swatchCount; ++s) {
        const float x0 = rMin.x + insetX + segW * static_cast<float>(s);
        const float x1 = x0 + segW - (s + 1 < swatchCount ? 1.5f : 0.0f);
        dl->AddRectFilled(ImVec2(x0, barY0), ImVec2(x1, barY1), swatches[s], 1.0f);
    }

    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    ImGui::PopID();
    return clicked;
}

bool PrimaryCrimsonButton(const char* label) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.84f, 0.11f, 0.23f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.96f, 0.17f, 0.30f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.70f, 0.08f, 0.19f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.00f, 0.35f, 0.45f, 0.80f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.00f, 1.00f, 1.00f, 1.00f));
    const bool clicked = ImGui::Button(label);
    ImGui::PopStyleColor(5);
    return clicked;
}

void ToFloat3(RgbColor rgb, float out[3]) {
    out[0] = static_cast<float>(rgb.r) / 255.0f;
    out[1] = static_cast<float>(rgb.g) / 255.0f;
    out[2] = static_cast<float>(rgb.b) / 255.0f;
}

RgbColor FromFloat3(const float in[3]) {
    auto channel = [](float v) -> std::uint8_t {
        const float clamped = std::clamp(v, 0.0f, 1.0f);
        return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(clamped * 255.0f)), 0, 255));
    };
    return {channel(in[0]), channel(in[1]), channel(in[2])};
}

bool ColorPickerRow(const char* label, RgbColor& color) {
    float rgb[3]{};
    ToFloat3(color, rgb);
    if (ImGui::ColorEdit3(label, rgb, ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_DisplayHex)) {
        color = FromFloat3(rgb);
        return true;
    }
    return false;
}

} // namespace

ImGuiKey MapVirtualKeyToImGuiKey(WPARAM vk) {
    switch (vk) {
    case VK_TAB: return ImGuiKey_Tab;
    case VK_LEFT: return ImGuiKey_LeftArrow;
    case VK_RIGHT: return ImGuiKey_RightArrow;
    case VK_UP: return ImGuiKey_UpArrow;
    case VK_DOWN: return ImGuiKey_DownArrow;
    case VK_PRIOR: return ImGuiKey_PageUp;
    case VK_NEXT: return ImGuiKey_PageDown;
    case VK_HOME: return ImGuiKey_Home;
    case VK_END: return ImGuiKey_End;
    case VK_INSERT: return ImGuiKey_Insert;
    case VK_DELETE: return ImGuiKey_Delete;
    case VK_BACK: return ImGuiKey_Backspace;
    case VK_SPACE: return ImGuiKey_Space;
    case VK_RETURN: return ImGuiKey_Enter;
    case VK_ESCAPE: return ImGuiKey_Escape;

    case VK_SHIFT:
    case VK_LSHIFT: return ImGuiKey_LeftShift;
    case VK_RSHIFT: return ImGuiKey_RightShift;
    case VK_CONTROL:
    case VK_LCONTROL: return ImGuiKey_LeftCtrl;
    case VK_RCONTROL: return ImGuiKey_RightCtrl;
    case VK_MENU:
    case VK_LMENU: return ImGuiKey_LeftAlt;
    case VK_RMENU: return ImGuiKey_RightAlt;
    case VK_LWIN: return ImGuiKey_LeftSuper;
    case VK_RWIN: return ImGuiKey_RightSuper;

    case VK_OEM_7: return ImGuiKey_Apostrophe;
    case VK_OEM_COMMA: return ImGuiKey_Comma;
    case VK_OEM_MINUS: return ImGuiKey_Minus;
    case VK_OEM_PERIOD: return ImGuiKey_Period;
    case VK_OEM_2: return ImGuiKey_Slash;
    case VK_OEM_1: return ImGuiKey_Semicolon;
    case VK_OEM_PLUS: return ImGuiKey_Equal;
    case VK_OEM_4: return ImGuiKey_LeftBracket;
    case VK_OEM_5: return ImGuiKey_Backslash;
    case VK_OEM_6: return ImGuiKey_RightBracket;
    case VK_OEM_3: return ImGuiKey_GraveAccent;
    case VK_CAPITAL: return ImGuiKey_CapsLock;
    case VK_SCROLL: return ImGuiKey_ScrollLock;
    case VK_NUMLOCK: return ImGuiKey_NumLock;
    case VK_SNAPSHOT: return ImGuiKey_PrintScreen;
    case VK_PAUSE: return ImGuiKey_Pause;
    case VK_DECIMAL: return ImGuiKey_KeypadDecimal;
    case VK_DIVIDE: return ImGuiKey_KeypadDivide;
    case VK_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
    case VK_ADD: return ImGuiKey_KeypadAdd;
    default: break;
    }

    if (vk >= '0' && vk <= '9') {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (vk - '0'));
    }
    if (vk >= 'A' && vk <= 'Z') {
        return static_cast<ImGuiKey>(ImGuiKey_A + (vk - 'A'));
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        return static_cast<ImGuiKey>(ImGuiKey_Keypad0 + (vk - VK_NUMPAD0));
    }
    if (vk >= VK_F1 && vk <= VK_F12) {
        return static_cast<ImGuiKey>(ImGuiKey_F1 + (vk - VK_F1));
    }
    return ImGuiKey_None;
}

void InputEventQueue::MouseMove(int clientX, int clientY, int clientWidth, int clientHeight) {
    std::lock_guard lock(mutex_);
    events_.push_back(Event{Kind::MouseMove, clientX, clientY, clientWidth, clientHeight, 0, 0.0f, ImGuiKey_None, 0, false});
}

void InputEventQueue::MouseButton(int button, bool down) {
    std::lock_guard lock(mutex_);
    events_.push_back(Event{Kind::MouseButton, 0, 0, 0, 0, button, 0.0f, ImGuiKey_None, 0, down});
}

void InputEventQueue::MouseWheel(float wheelY) {
    std::lock_guard lock(mutex_);
    events_.push_back(Event{Kind::MouseWheel, 0, 0, 0, 0, 0, wheelY, ImGuiKey_None, 0, false});
}

void InputEventQueue::Key(ImGuiKey key, bool down) {
    if (key == ImGuiKey_None) return;
    std::lock_guard lock(mutex_);
    events_.push_back(Event{Kind::Key, 0, 0, 0, 0, 0, 0.0f, key, 0, down});
}

void InputEventQueue::Char(unsigned short utf16) {
    std::lock_guard lock(mutex_);
    events_.push_back(Event{Kind::Char, 0, 0, 0, 0, 0, 0.0f, ImGuiKey_None, utf16, false});
}

void InputEventQueue::ClearAndResetInputs() {
    std::lock_guard lock(mutex_);
    events_.clear();
    resetImGuiInputs_ = true;
}

void InputEventQueue::DrainToImGui(ImGuiIO& io) {
    bool reset = false;
    std::vector<Event> batch;
    {
        std::lock_guard lock(mutex_);
        reset = resetImGuiInputs_;
        resetImGuiInputs_ = false;
        batch.swap(events_);
    }

    if (reset) {
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
    }

    for (const auto& ev : batch) {
        switch (ev.kind) {
        case Kind::MouseMove:
            if (ev.width > 0 && ev.height > 0 && io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f) {
                const float scaledX = static_cast<float>(ev.x) * io.DisplaySize.x / static_cast<float>(ev.width);
                const float scaledY = static_cast<float>(ev.y) * io.DisplaySize.y / static_cast<float>(ev.height);
                io.AddMousePosEvent(scaledX, scaledY);
            }
            break;
        case Kind::MouseButton:
            if (ev.button >= 0 && ev.button < 5) {
                io.AddMouseButtonEvent(ev.button, ev.down);
            }
            break;
        case Kind::MouseWheel:
            io.AddMouseWheelEvent(0.0f, ev.wheelY);
            break;
        case Kind::Key:
            if (ev.key != ImGuiKey_None) {
                io.AddKeyEvent(ev.key, ev.down);
                if (ev.key == ImGuiKey_LeftShift || ev.key == ImGuiKey_RightShift) {
                    io.AddKeyEvent(ImGuiMod_Shift, ev.down);
                } else if (ev.key == ImGuiKey_LeftCtrl || ev.key == ImGuiKey_RightCtrl) {
                    io.AddKeyEvent(ImGuiMod_Ctrl, ev.down);
                } else if (ev.key == ImGuiKey_LeftAlt || ev.key == ImGuiKey_RightAlt) {
                    io.AddKeyEvent(ImGuiMod_Alt, ev.down);
                } else if (ev.key == ImGuiKey_LeftSuper || ev.key == ImGuiKey_RightSuper) {
                    io.AddKeyEvent(ImGuiMod_Super, ev.down);
                }
            }
            break;
        case Kind::Char:
            io.AddInputCharacterUTF16(ev.ch);
            break;
        }
    }
}

void HudUiState::ResetPreviewPeak() {
    previewPeakXY_ = 0.0f;
    previewPeakTimestamp_ = 0;
    hasPreviewPeak_ = false;
}

SpeedVisualState HudUiState::BuildPreviewState(float deltaSeconds,
                                             ULONGLONG now,
                                             float peakHoldSeconds,
                                             float& outPreviewPeakXY,
                                             bool& outHasPreviewPeak) {
    float delta = 0.0f;
    if (previewSweep) {
        const float dt = std::clamp(deltaSeconds, 0.001f, 0.25f);
        previewPhase_ += dt * 1.4f;
        if (previewPhase_ > 6.2831853f) {
            previewPhase_ -= 6.2831853f;
        }
        const float previous = lastSweepSpeed_;
        previewSpeed = 525.0f + 475.0f * std::sin(previewPhase_);
        lastSweepSpeed_ = previewSpeed;
        delta = (previewSpeed - previous) * 10.0f;
    } else {
        previewSpeed = std::clamp(previewSpeed, 0.0f, 2000.0f);
        previewBaseSpeed = std::clamp(previewBaseSpeed, 0.0f, 2000.0f);
        lastSweepSpeed_ = previewSpeed;
        delta = previewSpeed - previewBaseSpeed;
    }

    const float hold = std::isfinite(peakHoldSeconds) ? std::clamp(peakHoldSeconds, 0.0f, 30.0f) : 3.0f;
    if (!hasPreviewPeak_ || previewSpeed >= previewPeakXY_) {
        previewPeakXY_ = previewSpeed;
        previewPeakTimestamp_ = now;
        hasPreviewPeak_ = true;
    } else if (hold > 0.0f && now >= previewPeakTimestamp_ &&
               static_cast<double>(now - previewPeakTimestamp_) > static_cast<double>(hold) * 1000.0) {
        previewPeakXY_ = previewSpeed;
        previewPeakTimestamp_ = now;
    }

    outPreviewPeakXY = previewPeakXY_;
    outHasPreviewPeak = hasPreviewPeak_;
    return {previewSpeed, delta, true, true};
}

void ApplyBlackRedTheme(ImGuiStyle& style) {
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 5.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.TabBorderSize = 0.0f;
    style.TabBarBorderSize = 1.0f;
    style.TabBarOverlineSize = 2.0f;

    style.WindowPadding = ImVec2(16.0f, 14.0f);
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.ScrollbarSize = 10.0f;
    style.GrabMinSize = 12.0f;
    style.WindowTitleAlign = ImVec2(0.02f, 0.50f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                      = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);
    c[ImGuiCol_TextDisabled]              = ImVec4(0.54f, 0.57f, 0.64f, 1.00f);
    c[ImGuiCol_WindowBg]                  = ImVec4(0.047f, 0.051f, 0.067f, 0.96f);
    c[ImGuiCol_ChildBg]                   = ImVec4(0.067f, 0.071f, 0.094f, 0.96f);
    c[ImGuiCol_PopupBg]                   = ImVec4(0.059f, 0.063f, 0.082f, 0.98f);
    c[ImGuiCol_Border]                    = ImVec4(0.24f, 0.13f, 0.16f, 0.72f);
    c[ImGuiCol_BorderShadow]              = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    c[ImGuiCol_FrameBg]                   = ImVec4(0.102f, 0.106f, 0.137f, 1.00f);
    c[ImGuiCol_FrameBgHovered]            = ImVec4(0.175f, 0.114f, 0.138f, 1.00f);
    c[ImGuiCol_FrameBgActive]             = ImVec4(0.255f, 0.106f, 0.141f, 1.00f);

    c[ImGuiCol_TitleBg]                   = ImVec4(0.039f, 0.043f, 0.055f, 1.00f);
    c[ImGuiCol_TitleBgActive]             = ImVec4(0.055f, 0.045f, 0.062f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]          = ImVec4(0.039f, 0.043f, 0.055f, 0.85f);
    c[ImGuiCol_MenuBarBg]                 = ImVec4(0.059f, 0.063f, 0.082f, 1.00f);

    c[ImGuiCol_ScrollbarBg]               = ImVec4(0.047f, 0.051f, 0.067f, 0.65f);
    c[ImGuiCol_ScrollbarGrab]             = ImVec4(0.30f, 0.16f, 0.20f, 0.85f);
    c[ImGuiCol_ScrollbarGrabHovered]      = ImVec4(0.78f, 0.14f, 0.25f, 0.95f);
    c[ImGuiCol_ScrollbarGrabActive]       = ImVec4(0.96f, 0.18f, 0.31f, 1.00f);

    c[ImGuiCol_CheckMark]                 = ImVec4(0.98f, 0.20f, 0.33f, 1.00f);
    c[ImGuiCol_SliderGrab]                = ImVec4(0.86f, 0.13f, 0.25f, 1.00f);
    c[ImGuiCol_SliderGrabActive]          = ImVec4(1.00f, 0.24f, 0.36f, 1.00f);

    c[ImGuiCol_Button]                    = ImVec4(0.118f, 0.122f, 0.157f, 1.00f);
    c[ImGuiCol_ButtonHovered]             = ImVec4(0.76f, 0.13f, 0.24f, 0.92f);
    c[ImGuiCol_ButtonActive]              = ImVec4(0.92f, 0.16f, 0.29f, 1.00f);

    c[ImGuiCol_Header]                    = ImVec4(0.56f, 0.10f, 0.19f, 0.45f);
    c[ImGuiCol_HeaderHovered]             = ImVec4(0.82f, 0.14f, 0.26f, 0.85f);
    c[ImGuiCol_HeaderActive]              = ImVec4(0.95f, 0.18f, 0.31f, 1.00f);

    c[ImGuiCol_Separator]                 = ImVec4(0.32f, 0.14f, 0.18f, 0.55f);
    c[ImGuiCol_SeparatorHovered]          = ImVec4(0.86f, 0.15f, 0.27f, 0.85f);
    c[ImGuiCol_SeparatorActive]           = ImVec4(1.00f, 0.20f, 0.33f, 1.00f);

    c[ImGuiCol_ResizeGrip]                = ImVec4(0.86f, 0.13f, 0.25f, 0.28f);
    c[ImGuiCol_ResizeGripHovered]         = ImVec4(0.95f, 0.18f, 0.31f, 0.75f);
    c[ImGuiCol_ResizeGripActive]          = ImVec4(1.00f, 0.24f, 0.36f, 0.98f);

    c[ImGuiCol_Tab]                       = ImVec4(0.088f, 0.092f, 0.120f, 1.00f);
    c[ImGuiCol_TabHovered]                = ImVec4(0.58f, 0.11f, 0.20f, 0.88f);
    c[ImGuiCol_TabSelected]               = ImVec4(0.175f, 0.082f, 0.110f, 1.00f);
    c[ImGuiCol_TabSelectedOverline]       = ImVec4(0.98f, 0.17f, 0.30f, 1.00f);
    c[ImGuiCol_TabDimmed]                 = ImVec4(0.075f, 0.078f, 0.102f, 1.00f);
    c[ImGuiCol_TabDimmedSelected]         = ImVec4(0.145f, 0.078f, 0.102f, 1.00f);
    c[ImGuiCol_TabDimmedSelectedOverline] = ImVec4(0.68f, 0.12f, 0.21f, 0.85f);

    c[ImGuiCol_TextSelectedBg]            = ImVec4(0.86f, 0.13f, 0.25f, 0.42f);
    c[ImGuiCol_NavCursor]                 = ImVec4(0.98f, 0.18f, 0.31f, 1.00f);
}

const char* QuickDragHintText(HudLanguage language, bool saveFailed) {
    const UiText& t = TextFor(language);
    return saveFailed ? t.quickDragSaveFailed : t.quickDragHint;
}

const char* CollectUiGlyphText() {
    static const std::string kAllGlyphs = []() {
        std::string all = "中文EN·";
        const char* fields[] = {
            kTextZh.windowTitle, kTextZh.previewFmt, kTextZh.liveFmt, kTextZh.modeSpectator, kTextZh.modeLocal,
            kTextZh.liveWaiting, kTextZh.saveFailed, kTextZh.presetsLabel,
            kTextZh.tabGeneral, kTextZh.anchorX, kTextZh.anchorY, kTextZh.quickPositions,
            kTextZh.posBottomCenter, kTextZh.posSubCrosshair, kTextZh.posTopLeft, kTextZh.posCenterX,
            kTextZh.fontSize, kTextZh.decimals, kTextZh.alignment, kTextZh.alignCenter, kTextZh.alignLeft,
            kTextZh.alignRight, kTextZh.showUnit,
            kTextZh.tabColors, kTextZh.colorMode, kTextZh.modeSolid, kTextZh.modeDelta, kTextZh.modeThreshold,
            kTextZh.textOpacity, kTextZh.baseColor, kTextZh.accelColor, kTextZh.decelColor,
            kTextZh.accelThreshold, kTextZh.decelThreshold, kTextZh.thresholdBlend,
            kTextZh.tier1Speed, kTextZh.tier1Color, kTextZh.tier2Speed, kTextZh.tier2Color,
            kTextZh.tier3Speed, kTextZh.tier3Color,
            kTextZh.tabVisuals, kTextZh.dropShadow, kTextZh.shadowOffset, kTextZh.shadowAlpha, kTextZh.shadowColor,
            kTextZh.outline8Way, kTextZh.outlineThickness, kTextZh.outlineAlpha, kTextZh.outlineColor,
            kTextZh.bgPill, kTextZh.bgColor, kTextZh.bgAlpha, kTextZh.bgPaddingX, kTextZh.bgPaddingY, kTextZh.bgRounding,
            kTextZh.tabSmoothing, kTextZh.smoothingHelp, kTextZh.localSmoothing, kTextZh.spectatorWindow,
            kTextZh.spectatorSmoothing, kTextZh.respPresets, kTextZh.respLegacy, kTextZh.respCrisp,
            kTextZh.respSmooth, kTextZh.respCinematic,
            kTextZh.tabExtras, kTextZh.showPeak, kTextZh.peakHold, kTextZh.peakHoldFmt, kTextZh.resetPeak,
            kTextZh.trendIndicator, kTextZh.previewHeader, kTextZh.enablePreview, kTextZh.autoSweep,
            kTextZh.previewSpeed, kTextZh.deltaBaseline,
            kTextZh.footerTip, kTextZh.reloadIni, kTextZh.resetDefaults, kTextZh.closeBtn,
            kTextZh.quickDragHint, kTextZh.quickDragSaveFailed,
            kTextZh.badgePreview, kTextZh.badgeWaiting,
            kTextZh.secPosition, kTextZh.secTypography, kTextZh.secColorCore, kTextZh.secColorDetail,
            kTextZh.secShadow, kTextZh.secOutline, kTextZh.secBackground, kTextZh.secResponse,
            kTextZh.secExtras, kTextZh.secPreview,
        };
        for (const char* s : fields) {
            if (s) all.append(s);
        }
        for (int i = 0; i < PresetCount(); ++i) {
            all.append(PresetName(i, HudLanguage::ZhCN));
        }
        return all;
    }();
    return kAllGlyphs.c_str();
}

HudUiActions HudUiState::DrawSettingsWindow(HudSettings& settings,
                                            const SpeedSnapshot& liveSnapshot,
                                            const HudUiCallbacks& callbacks) {
    HudUiActions actions{};
    ApplyBlackRedTheme(ImGui::GetStyle());

    const HudLanguage lang = (settings.language == static_cast<int>(HudLanguage::EnUS))
        ? HudLanguage::EnUS
        : HudLanguage::ZhCN;
    const UiText& t = TextFor(lang);

    auto& io = ImGui::GetIO();
    ImFont* hudFont = (io.Fonts && io.Fonts->Fonts.Size > 0 && io.Fonts->Fonts[0])
        ? io.Fonts->Fonts[0]
        : ImGui::GetFont();
    const bool pushedUiFont = io.Fonts && io.Fonts->Fonts.Size > 1 && io.Fonts->Fonts[1] != nullptr;
    if (pushedUiFont) {
        ImGui::PushFont(io.Fonts->Fonts[1]);
    }

    ImGui::SetNextWindowSize(ImVec2(560.0f, 610.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(480.0f, 440.0f), ImVec2(920.0f, 920.0f));
    ImGui::SetNextWindowPos(ImVec2(32.0f, 32.0f), ImGuiCond_FirstUseEver);

    bool windowOpen = true;
    if (ImGui::Begin(t.windowTitle, &windowOpen, ImGuiWindowFlags_NoCollapse)) {
        auto* winDl = ImGui::GetWindowDrawList();
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winSize = ImGui::GetWindowSize();

        // Top-edge crimson laser accent strip + subtle atmospheric crimson glow
        winDl->AddRectFilledMultiColor(
            ImVec2(winPos.x + 1.0f, winPos.y + 1.0f),
            ImVec2(winPos.x + winSize.x - 1.0f, winPos.y + 3.0f),
            IM_COL32(255, 36, 72, 255),
            IM_COL32(170, 16, 42, 220),
            IM_COL32(170, 16, 42, 220),
            IM_COL32(255, 36, 72, 255));
        winDl->AddRectFilledMultiColor(
            ImVec2(winPos.x + 1.0f, winPos.y + 3.0f),
            ImVec2(winPos.x + winSize.x - 1.0f, winPos.y + 30.0f),
            IM_COL32(220, 24, 56, 26),
            IM_COL32(120, 12, 32, 8),
            IM_COL32(12, 13, 18, 0),
            IM_COL32(12, 13, 18, 0));

        // --- Tactical Telemetry Hero Card ---
        const float heroHeight = 64.0f;
        const ImVec2 heroMin = ImGui::GetCursorScreenPos();
        const float heroWidth = ImGui::GetContentRegionAvail().x;
        const ImVec2 heroMax(heroMin.x + heroWidth, heroMin.y + heroHeight);

        winDl->AddRectFilled(heroMin, heroMax, IM_COL32(17, 19, 26, 248), 6.0f);
        winDl->AddRectFilledMultiColor(
            ImVec2(heroMin.x + 3.0f, heroMin.y + 1.0f),
            ImVec2(heroMin.x + heroWidth * 0.42f, heroMax.y - 1.0f),
            IM_COL32(220, 28, 60, 34),
            IM_COL32(220, 28, 60, 0),
            IM_COL32(220, 28, 60, 0),
            IM_COL32(220, 28, 60, 24));
        winDl->AddRect(heroMin, heroMax, IM_COL32(68, 30, 40, 190), 6.0f, 0, 1.0f);
        // 3px crimson left accent bar
        winDl->AddRectFilled(
            ImVec2(heroMin.x, heroMin.y + 4.0f),
            ImVec2(heroMin.x + 3.5f, heroMax.y - 4.0f),
            IM_COL32(244, 38, 72, 255),
            2.0f);

        const bool hasSpeed = previewEnabled || liveSnapshot.valid;
        const float shownSpeed = previewEnabled ? previewSpeed : (liveSnapshot.valid ? liveSnapshot.smoothedXY : 0.0f);
        const char* badgeText = previewEnabled
            ? t.badgePreview
            : (liveSnapshot.valid ? (callbacks.isSpectator ? t.modeSpectator : t.modeLocal) : t.badgeWaiting);
        const char* subtitleText = previewEnabled
            ? t.previewFmt
            : (liveSnapshot.valid ? t.liveFmt : t.liveWaiting);
        const ImU32 dotCoreCol = previewEnabled
            ? IM_COL32(255, 184, 77, 255)
            : (liveSnapshot.valid ? IM_COL32(255, 42, 76, 255) : IM_COL32(115, 122, 138, 220));
        const ImU32 dotHaloCol = previewEnabled
            ? IM_COL32(255, 184, 77, 68)
            : (liveSnapshot.valid ? IM_COL32(255, 42, 76, 78) : IM_COL32(115, 122, 138, 36));

        // Status indicator dot
        const ImVec2 dotCenter(heroMin.x + 19.0f, heroMin.y + 22.0f);
        winDl->AddCircleFilled(dotCenter, 7.5f, dotHaloCol, 16);
        winDl->AddCircleFilled(dotCenter, 3.8f, dotCoreCol, 16);

        // Big crisp speed readout
        char speedBuf[48]{};
        if (hasSpeed) {
            std::snprintf(speedBuf, sizeof(speedBuf), "%.*f u/s", settings.decimals, shownSpeed);
        } else {
            std::snprintf(speedBuf, sizeof(speedBuf), "--.-- u/s");
        }
        const float speedFontSize = 23.0f;
        const ImVec2 speedPos(heroMin.x + 33.0f, heroMin.y + 10.0f);
        winDl->AddText(hudFont, speedFontSize, speedPos, IM_COL32(246, 248, 252, 255), speedBuf);
        const ImVec2 speedSize = hudFont->CalcTextSizeA(speedFontSize, FLT_MAX, 0.0f, speedBuf);

        // Compact mode badge pill beside readout
        const ImVec2 badgeTextSize = ImGui::CalcTextSize(badgeText);
        const ImVec2 badgeMin(speedPos.x + speedSize.x + 10.0f, heroMin.y + 12.0f);
        const ImVec2 badgeMax(badgeMin.x + badgeTextSize.x + 14.0f, badgeMin.y + badgeTextSize.y + 4.0f);
        const ImU32 badgeBg = previewEnabled ? IM_COL32(95, 62, 18, 175) : IM_COL32(110, 18, 36, 175);
        const ImU32 badgeBorder = previewEnabled ? IM_COL32(255, 184, 77, 210) : IM_COL32(244, 42, 75, 220);
        const ImU32 badgeTextCol = previewEnabled ? IM_COL32(255, 220, 148, 255) : IM_COL32(255, 195, 206, 255);
        winDl->AddRectFilled(badgeMin, badgeMax, badgeBg, 4.0f);
        winDl->AddRect(badgeMin, badgeMax, badgeBorder, 4.0f, 0, 1.0f);
        winDl->AddText(ImVec2(badgeMin.x + 7.0f, badgeMin.y + 2.0f), badgeTextCol, badgeText);

        // Subtitle line inside hero card
        winDl->AddText(ImVec2(heroMin.x + 16.0f, heroMin.y + 39.0f), IM_COL32(146, 152, 168, 235), subtitleText);

        // Right-aligned segmented language capsule (中文 | EN)
        const float zhW = ImGui::CalcTextSize("中文").x + 20.0f;
        const float enW = ImGui::CalcTextSize("EN").x + 20.0f;
        const float segGap = 4.0f;
        const float capPad = 4.0f;
        const float capW = zhW + enW + segGap + capPad * 2.0f;
        const float capH = ImGui::GetTextLineHeight() + 6.0f + capPad * 2.0f;
        const ImVec2 capMin(heroMax.x - capW - 12.0f, heroMin.y + 10.0f);
        const ImVec2 capMax(capMin.x + capW, capMin.y + capH);
        winDl->AddRectFilled(capMin, capMax, IM_COL32(10, 11, 15, 240), 6.0f);
        winDl->AddRect(capMin, capMax, IM_COL32(62, 28, 38, 200), 6.0f, 0, 1.0f);

        ImGui::SetCursorScreenPos(ImVec2(capMin.x + capPad, capMin.y + capPad));
        if (SegmentedLangButton("中文###LangZh", lang == HudLanguage::ZhCN) && lang != HudLanguage::ZhCN) {
            settings.language = static_cast<int>(HudLanguage::ZhCN);
            actions.settingsChanged = true;
        }
        ImGui::SameLine(0.0f, segGap);
        if (SegmentedLangButton("EN###LangEn", lang == HudLanguage::EnUS) && lang != HudLanguage::EnUS) {
            settings.language = static_cast<int>(HudLanguage::EnUS);
            actions.settingsChanged = true;
        }

        // Advance cursor cleanly below the hero card
        ImGui::SetCursorScreenPos(ImVec2(heroMin.x, heroMax.y + 8.0f));

        if (callbacks.saveFailed) {
            const ImVec2 warnMin = ImGui::GetCursorScreenPos();
            const float warnW = ImGui::GetContentRegionAvail().x;
            const float warnH = ImGui::GetTextLineHeight() + 10.0f;
            winDl->AddRectFilled(warnMin, ImVec2(warnMin.x + warnW, warnMin.y + warnH), IM_COL32(110, 18, 28, 210), 4.0f);
            winDl->AddRect(warnMin, ImVec2(warnMin.x + warnW, warnMin.y + warnH), IM_COL32(255, 64, 86, 230), 4.0f);
            ImGui::SetCursorScreenPos(ImVec2(warnMin.x + 10.0f, warnMin.y + 5.0f));
            ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.82f, 1.0f), "%s", t.saveFailed);
            ImGui::SetCursorScreenPos(ImVec2(warnMin.x, warnMin.y + warnH + 6.0f));
        }

        // --- Compact Preset Strip with Color Swatches ---
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.60f, 0.63f, 0.70f, 1.00f));
        ImGui::TextUnformatted(t.presetsLabel);
        ImGui::PopStyleColor();
        for (int i = 0; i < PresetCount(); ++i) {
            if (i > 0 && i != 3) {
                ImGui::SameLine();
            }
            if (PresetSwatchButton(i, PresetName(i, lang))) {
                ApplyPreset(settings, static_cast<HudPreset>(i));
                actions.settingsChanged = true;
            }
        }

        ImGui::Spacing();

        // --- Scrollable Tab Workspace (keeps Footer pinned cleanly at bottom) ---
        const float footerHeight = ImGui::GetTextLineHeight() + ImGui::GetFrameHeight() + 26.0f;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
        if (ImGui::BeginChild("##SettingsBody", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_Borders)) {
            if (ImGui::BeginTabBar("SettingsTabs")) {
                if (ImGui::BeginTabItem(t.tabGeneral)) {
                    DrawSectionHeader(t.secPosition);
                    if (ImGui::SliderFloat(t.anchorX, &settings.x, 0.0f, 1.0f, "%.3f")) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::SliderFloat(t.anchorY, &settings.y, 0.0f, 1.0f, "%.3f")) {
                        actions.settingsChanged = true;
                    }
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.65f, 0.72f, 1.00f));
                    ImGui::TextUnformatted(t.quickPositions);
                    ImGui::PopStyleColor();
                    if (ImGui::Button(t.posBottomCenter)) {
                        settings.x = 0.50f;
                        settings.y = 0.72f;
                        settings.alignment = 0;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.posSubCrosshair)) {
                        settings.x = 0.50f;
                        settings.y = 0.56f;
                        settings.alignment = 0;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.posTopLeft)) {
                        settings.x = 0.03f;
                        settings.y = 0.04f;
                        settings.alignment = 1;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.posCenterX)) {
                        settings.x = 0.50f;
                        actions.settingsChanged = true;
                    }

                    DrawSectionHeader(t.secTypography);
                    if (ImGui::SliderFloat(t.fontSize, &settings.size, 12.0f, 96.0f, "%.0f px")) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::SliderInt(t.decimals, &settings.decimals, 0, 2)) {
                        actions.settingsChanged = true;
                    }
                    const char* alignments[] = {t.alignCenter, t.alignLeft, t.alignRight};
                    if (ImGui::Combo(t.alignment, &settings.alignment, alignments, 3)) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::Checkbox(t.showUnit, &settings.showUnit)) {
                        actions.settingsChanged = true;
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem(t.tabColors)) {
                    DrawSectionHeader(t.secColorCore);
                    const char* modes[] = {t.modeSolid, t.modeDelta, t.modeThreshold};
                    if (ImGui::Combo(t.colorMode, &settings.colorMode, modes, 3)) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::SliderFloat(t.textOpacity, &settings.textAlpha, 0.05f, 1.0f, "%.2f")) {
                        actions.settingsChanged = true;
                    }
                    if (ColorPickerRow(t.baseColor, settings.baseColor)) {
                        actions.settingsChanged = true;
                    }

                    if (settings.colorMode == static_cast<int>(HudColorMode::Delta)) {
                        DrawSectionHeader(t.secColorDetail);
                        if (ColorPickerRow(t.accelColor, settings.accelColor)) {
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.decelColor, settings.decelColor)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.accelThreshold, &settings.accelThreshold, 0.0f, 500.0f, "%.1f u/s")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.decelThreshold, &settings.decelThreshold, 0.0f, 500.0f, "%.1f u/s")) {
                            actions.settingsChanged = true;
                        }
                    } else if (settings.colorMode == static_cast<int>(HudColorMode::Threshold)) {
                        DrawSectionHeader(t.secColorDetail);
                        if (ImGui::Checkbox(t.thresholdBlend, &settings.thresholdBlend)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.tier1Speed, &settings.tier1Speed, 0.0f, 10000.0f, "%.0f u/s")) {
                            settings.tier2Speed = std::max(settings.tier2Speed, settings.tier1Speed);
                            settings.tier3Speed = std::max(settings.tier3Speed, settings.tier2Speed);
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.tier1Color, settings.tier1Color)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.tier2Speed, &settings.tier2Speed, 0.0f, 10000.0f, "%.0f u/s")) {
                            settings.tier1Speed = std::min(settings.tier1Speed, settings.tier2Speed);
                            settings.tier3Speed = std::max(settings.tier3Speed, settings.tier2Speed);
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.tier2Color, settings.tier2Color)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.tier3Speed, &settings.tier3Speed, 0.0f, 10000.0f, "%.0f u/s")) {
                            settings.tier2Speed = std::min(settings.tier2Speed, settings.tier3Speed);
                            settings.tier1Speed = std::min(settings.tier1Speed, settings.tier2Speed);
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.tier3Color, settings.tier3Color)) {
                            actions.settingsChanged = true;
                        }
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem(t.tabVisuals)) {
                    DrawSectionHeader(t.secShadow);
                    if (ImGui::Checkbox(t.dropShadow, &settings.shadowEnabled)) {
                        actions.settingsChanged = true;
                    }
                    if (settings.shadowEnabled) {
                        if (ImGui::SliderFloat(t.shadowOffset, &settings.shadowOffset, 0.5f, 6.0f, "%.1f px")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.shadowAlpha, &settings.shadowAlpha, 0.0f, 1.0f, "%.2f")) {
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.shadowColor, settings.shadowColor)) {
                            actions.settingsChanged = true;
                        }
                    }

                    DrawSectionHeader(t.secOutline);
                    if (ImGui::Checkbox(t.outline8Way, &settings.outlineEnabled)) {
                        actions.settingsChanged = true;
                    }
                    if (settings.outlineEnabled) {
                        if (ImGui::SliderFloat(t.outlineThickness, &settings.outlineThickness, 1.0f, 3.0f, "%.1f px")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.outlineAlpha, &settings.outlineAlpha, 0.0f, 1.0f, "%.2f")) {
                            actions.settingsChanged = true;
                        }
                        if (ColorPickerRow(t.outlineColor, settings.outlineColor)) {
                            actions.settingsChanged = true;
                        }
                    }

                    DrawSectionHeader(t.secBackground);
                    if (ImGui::Checkbox(t.bgPill, &settings.bgEnabled)) {
                        actions.settingsChanged = true;
                    }
                    if (settings.bgEnabled) {
                        if (ColorPickerRow(t.bgColor, settings.bgColor)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.bgAlpha, &settings.bgAlpha, 0.0f, 1.0f, "%.2f")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.bgPaddingX, &settings.bgPaddingX, 2.0f, 32.0f, "%.0f px")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.bgPaddingY, &settings.bgPaddingY, 2.0f, 24.0f, "%.0f px")) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::SliderFloat(t.bgRounding, &settings.bgRounding, 0.0f, 24.0f, "%.0f px")) {
                            actions.settingsChanged = true;
                        }
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem(t.tabSmoothing)) {
                    DrawSectionHeader(t.secResponse);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.64f, 0.67f, 0.74f, 1.00f));
                    ImGui::TextWrapped("%s", t.smoothingHelp);
                    ImGui::PopStyleColor();
                    ImGui::Spacing();
                    if (ImGui::SliderFloat(t.localSmoothing, &settings.localSmoothingMs, 0.0f, 500.0f, "%.0f ms")) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::SliderFloat(t.spectatorWindow, &settings.spectatorWindowMs, 0.0f, 500.0f, "%.0f ms")) {
                        actions.settingsChanged = true;
                    }
                    if (ImGui::SliderFloat(t.spectatorSmoothing, &settings.spectatorSmoothingMs, 0.0f, 500.0f, "%.0f ms")) {
                        actions.settingsChanged = true;
                    }

                    ImGui::Spacing();
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.62f, 0.65f, 0.72f, 1.00f));
                    ImGui::TextUnformatted(t.respPresets);
                    ImGui::PopStyleColor();
                    if (ImGui::Button(t.respLegacy)) {
                        settings.localSmoothingMs = 0.0f;
                        settings.spectatorWindowMs = 120.0f;
                        settings.spectatorSmoothingMs = 0.0f;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.respCrisp)) {
                        settings.localSmoothingMs = 25.0f;
                        settings.spectatorWindowMs = 60.0f;
                        settings.spectatorSmoothingMs = 25.0f;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.respSmooth)) {
                        settings.localSmoothingMs = 80.0f;
                        settings.spectatorWindowMs = 120.0f;
                        settings.spectatorSmoothingMs = 80.0f;
                        actions.settingsChanged = true;
                    }
                    ImGui::SameLine();
                    if (ImGui::Button(t.respCinematic)) {
                        settings.localSmoothingMs = 160.0f;
                        settings.spectatorWindowMs = 180.0f;
                        settings.spectatorSmoothingMs = 140.0f;
                        actions.settingsChanged = true;
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem(t.tabExtras)) {
                    DrawSectionHeader(t.secExtras);
                    if (ImGui::Checkbox(t.showPeak, &settings.showPeak)) {
                        actions.settingsChanged = true;
                    }
                    if (settings.showPeak) {
                        if (ImGui::SliderFloat(t.peakHold, &settings.peakHoldSeconds, 0.0f, 30.0f, t.peakHoldFmt)) {
                            actions.settingsChanged = true;
                        }
                        if (ImGui::Button(t.resetPeak)) {
                            actions.resetPeakRequested = true;
                        }
                    }
                    if (ImGui::Checkbox(t.trendIndicator, &settings.trendIndicator)) {
                        actions.settingsChanged = true;
                    }

                    DrawSectionHeader(t.secPreview);
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.64f, 0.67f, 0.74f, 1.00f));
                    ImGui::TextWrapped("%s", t.previewHeader);
                    ImGui::PopStyleColor();
                    ImGui::Checkbox(t.enablePreview, &previewEnabled);
                    if (previewEnabled) {
                        ImGui::Checkbox(t.autoSweep, &previewSweep);
                        if (!previewSweep) {
                            ImGui::SliderFloat(t.previewSpeed, &previewSpeed, 0.0f, 2000.0f, "%.1f u/s");
                            ImGui::SliderFloat(t.deltaBaseline, &previewBaseSpeed, 0.0f, 2000.0f, "%.1f u/s");
                        }
                    }
                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        if (actions.settingsChanged) {
            NormalizeSettings(settings);
        }

        // --- Pinned Tactical Footer ---
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.56f, 0.59f, 0.66f, 1.00f));
        ImGui::TextUnformatted(t.footerTip);
        ImGui::PopStyleColor();

        if (ImGui::Button(t.reloadIni)) {
            actions.reloadRequested = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(t.resetDefaults)) {
            const int keepLang = settings.language;
            settings = HudSettings{};
            settings.language = keepLang;
            NormalizeSettings(settings);
            actions.settingsChanged = true;
        }
        const float closeWidth = ImGui::CalcTextSize(t.closeBtn, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f + 12.0f;
        const float closeX = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - closeWidth;
        ImGui::SameLine();
        if (closeX > ImGui::GetCursorPosX()) {
            ImGui::SetCursorPosX(closeX);
        }
        if (PrimaryCrimsonButton(t.closeBtn)) {
            actions.closeRequested = true;
        }
    }
    ImGui::End();

    if (!windowOpen) {
        actions.closeRequested = true;
    }

    if (pushedUiFont) {
        ImGui::PopFont();
    }

    return actions;
}

} // namespace cssxy

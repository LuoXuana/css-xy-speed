#pragma once
#include "hud_config.hpp"
#include <cstdint>

namespace cssxy {

enum class TrendState : int {
    Steady = 0,
    Accelerating = 1,
    Decelerating = 2,
};

enum class HudPreset : int {
    ClassicLegacy = 0,
    AccelDecel = 1,
    SpeedTiers = 2,
    MinimalRecording = 3,
    HighContrastBroadcast = 4,
};

struct SpeedVisualState {
    float xy{};
    float delta{};
    bool valid{false};
    bool hasDelta{false};
};

// Matches Dear ImGui IM_COL32(R, G, B, A) default ABGR layout:
// ((A) << 24) | ((B) << 16) | ((G) << 8) | (R).
constexpr std::uint32_t PackAbgr(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    return (static_cast<std::uint32_t>(a) << 24) |
           (static_cast<std::uint32_t>(b) << 16) |
           (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(r);
}

constexpr std::uint32_t PackAbgr(RgbColor rgb, std::uint8_t a) {
    return PackAbgr(rgb.r, rgb.g, rgb.b, a);
}

TrendState ClassifyTrend(const HudSettings& settings, const SpeedVisualState& state);
std::uint32_t ResolveColorWithAlpha(RgbColor color, float alpha);
std::uint32_t ResolveHudColor(const HudSettings& settings, const SpeedVisualState& state);
std::uint32_t ResolveOutlineColor(const HudSettings& settings);
std::uint32_t ResolveShadowColor(const HudSettings& settings);
std::uint32_t ResolveBgColor(const HudSettings& settings);

int PresetCount();
const char* PresetName(HudPreset preset);
const char* PresetName(int index);
const char* PresetName(HudPreset preset, HudLanguage language);
const char* PresetName(int index, HudLanguage language);
void ApplyPreset(HudSettings& settings, HudPreset preset);

} // namespace cssxy

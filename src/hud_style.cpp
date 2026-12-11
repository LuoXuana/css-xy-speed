#include "hud_style.hpp"
#include <algorithm>
#include <cmath>

namespace cssxy {
namespace {

float SanitizeUnit(float value, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, 0.0f, 1.0f);
}

std::uint8_t AlphaByte(float alpha) {
    if (!std::isfinite(alpha)) return 255;
    const float clamped = std::clamp(alpha, 0.0f, 1.0f);
    return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(clamped * 255.0f)), 0, 255));
}

RgbColor LerpColor(RgbColor a, RgbColor b, float t) {
    const float u = std::isfinite(t) ? std::clamp(t, 0.0f, 1.0f) : 0.0f;
    auto lerpChannel = [u](std::uint8_t c0, std::uint8_t c1) -> std::uint8_t {
        const float mixed = static_cast<float>(c0) + (static_cast<float>(c1) - static_cast<float>(c0)) * u;
        return static_cast<std::uint8_t>(std::clamp(static_cast<int>(std::lround(mixed)), 0, 255));
    };
    return {
        lerpChannel(a.r, b.r),
        lerpChannel(a.g, b.g),
        lerpChannel(a.b, b.b),
    };
}

constexpr const char* kPresetNamesEn[] = {
    "Classic Legacy",
    "Accel / Decel",
    "Speed Tiers",
    "Minimal Recording",
    "High-Contrast Broadcast",
};

constexpr const char* kPresetNamesZh[] = {
    "经典原版",
    "加减速变色",
    "速度分档",
    "极简录屏",
    "高对比直播",
};

} // namespace

TrendState ClassifyTrend(const HudSettings& settings, const SpeedVisualState& state) {
    if (!state.valid || !state.hasDelta || !std::isfinite(state.delta)) {
        return TrendState::Steady;
    }
    const float accel = std::isfinite(settings.accelThreshold)
        ? std::clamp(settings.accelThreshold, 0.0f, 500.0f)
        : 1.0f;
    const float decel = std::isfinite(settings.decelThreshold)
        ? std::clamp(settings.decelThreshold, 0.0f, 500.0f)
        : 1.0f;

    if (decel == 0.0f && accel == 0.0f) {
        if (state.delta < 0.0f) return TrendState::Decelerating;
        if (state.delta > 0.0f) return TrendState::Accelerating;
        return TrendState::Steady;
    }

    const bool isDecel = (decel == 0.0f) ? (state.delta < 0.0f) : (state.delta <= -decel);
    if (isDecel) return TrendState::Decelerating;

    const bool isAccel = (accel == 0.0f) ? (state.delta > 0.0f) : (state.delta >= accel);
    if (isAccel) return TrendState::Accelerating;

    return TrendState::Steady;
}

std::uint32_t ResolveColorWithAlpha(RgbColor color, float alpha) {
    return PackAbgr(color, AlphaByte(alpha));
}

std::uint32_t ResolveHudColor(const HudSettings& settings, const SpeedVisualState& state) {
    const float textAlpha = SanitizeUnit(settings.textAlpha, 1.0f);
    const std::uint8_t a = AlphaByte(textAlpha);

    switch (static_cast<HudColorMode>(settings.colorMode)) {
    case HudColorMode::Solid:
        return PackAbgr(settings.baseColor, a);

    case HudColorMode::Delta: {
        switch (ClassifyTrend(settings, state)) {
        case TrendState::Decelerating:
            return PackAbgr(settings.decelColor, a);
        case TrendState::Accelerating:
            return PackAbgr(settings.accelColor, a);
        case TrendState::Steady:
        default:
            return PackAbgr(settings.baseColor, a);
        }
    }

    case HudColorMode::Threshold: {
        if (!state.valid || !std::isfinite(state.xy)) {
            return PackAbgr(settings.baseColor, a);
        }
        float t1 = std::isfinite(settings.tier1Speed) ? std::clamp(settings.tier1Speed, 0.0f, 10000.0f) : 250.0f;
        float t2 = std::isfinite(settings.tier2Speed) ? std::clamp(settings.tier2Speed, 0.0f, 10000.0f) : 450.0f;
        float t3 = std::isfinite(settings.tier3Speed) ? std::clamp(settings.tier3Speed, 0.0f, 10000.0f) : 800.0f;
        t2 = std::max(t2, t1);
        t3 = std::max(t3, t2);

        const float xy = state.xy;
        RgbColor rgb = settings.baseColor;
        if (!settings.thresholdBlend) {
            if (xy >= t3) rgb = settings.tier3Color;
            else if (xy >= t2) rgb = settings.tier2Color;
            else if (xy >= t1) rgb = settings.tier1Color;
            else rgb = settings.baseColor;
        } else {
            if (xy >= t3) {
                rgb = settings.tier3Color;
            } else if (xy >= t2) {
                rgb = LerpColor(settings.tier2Color, settings.tier3Color, (xy - t2) / std::max(t3 - t2, 1e-3f));
            } else if (xy >= t1) {
                rgb = LerpColor(settings.tier1Color, settings.tier2Color, (xy - t1) / std::max(t2 - t1, 1e-3f));
            } else if (xy > 0.0f) {
                rgb = LerpColor(settings.baseColor, settings.tier1Color, xy / std::max(t1, 1e-3f));
            } else {
                rgb = settings.baseColor;
            }
        }
        return PackAbgr(rgb, a);
    }

    default:
        return PackAbgr(settings.baseColor, a);
    }
}

std::uint32_t ResolveOutlineColor(const HudSettings& settings) {
    const float textAlpha = SanitizeUnit(settings.textAlpha, 1.0f);
    const float outlineAlpha = SanitizeUnit(settings.outlineAlpha, 0.90f);
    return PackAbgr(settings.outlineColor, AlphaByte(outlineAlpha * textAlpha));
}

std::uint32_t ResolveShadowColor(const HudSettings& settings) {
    const float textAlpha = SanitizeUnit(settings.textAlpha, 1.0f);
    const float shadowAlpha = SanitizeUnit(settings.shadowAlpha, 0.902f);
    return PackAbgr(settings.shadowColor, AlphaByte(shadowAlpha * textAlpha));
}

std::uint32_t ResolveBgColor(const HudSettings& settings) {
    const float bgAlpha = SanitizeUnit(settings.bgAlpha, 0.55f);
    return PackAbgr(settings.bgColor, AlphaByte(bgAlpha));
}

int PresetCount() {
    return static_cast<int>(sizeof(kPresetNamesEn) / sizeof(kPresetNamesEn[0]));
}

const char* PresetName(HudPreset preset) {
    return PresetName(static_cast<int>(preset), HudLanguage::EnUS);
}

const char* PresetName(int index) {
    return PresetName(index, HudLanguage::EnUS);
}

const char* PresetName(HudPreset preset, HudLanguage language) {
    return PresetName(static_cast<int>(preset), language);
}

const char* PresetName(int index, HudLanguage language) {
    const int safeIndex = (index < 0 || index >= PresetCount()) ? 0 : index;
    return (language == HudLanguage::ZhCN) ? kPresetNamesZh[safeIndex] : kPresetNamesEn[safeIndex];
}

void ApplyPreset(HudSettings& settings, HudPreset preset) {
    switch (preset) {
    case HudPreset::ClassicLegacy:
        settings.colorMode = static_cast<int>(HudColorMode::Delta);
        settings.baseColor = {255, 255, 255};
        settings.accelColor = {255, 255, 255};
        settings.decelColor = {255, 80, 80};
        settings.accelThreshold = 1.0f;
        settings.decelThreshold = 1.0f;
        settings.textAlpha = 1.0f;
        settings.showUnit = true;
        settings.shadowEnabled = true;
        settings.shadowOffset = 2.0f;
        settings.shadowAlpha = 0.902f;
        settings.shadowColor = {0, 0, 0};
        settings.outlineEnabled = false;
        settings.bgEnabled = false;
        break;

    case HudPreset::AccelDecel:
        settings.colorMode = static_cast<int>(HudColorMode::Delta);
        settings.baseColor = {255, 255, 255};
        settings.accelColor = {0x4A, 0xDE, 0x80};
        settings.decelColor = {0xFF, 0x52, 0x52};
        settings.accelThreshold = 1.0f;
        settings.decelThreshold = 1.0f;
        settings.textAlpha = 1.0f;
        settings.showUnit = true;
        settings.outlineEnabled = true;
        settings.outlineThickness = 1.0f;
        settings.outlineAlpha = 0.90f;
        settings.outlineColor = {0, 0, 0};
        settings.shadowEnabled = true;
        settings.shadowOffset = 2.0f;
        settings.shadowAlpha = 0.902f;
        settings.shadowColor = {0, 0, 0};
        settings.bgEnabled = false;
        break;

    case HudPreset::SpeedTiers:
        settings.colorMode = static_cast<int>(HudColorMode::Threshold);
        settings.tier1Speed = 250.0f;
        settings.tier2Speed = 450.0f;
        settings.tier3Speed = 800.0f;
        settings.baseColor = {255, 255, 255};
        settings.tier1Color = {0x5C, 0xE1, 0xE6};
        settings.tier2Color = {0x7C, 0xFF, 0x6B};
        settings.tier3Color = {0xFF, 0xB8, 0x4D};
        settings.thresholdBlend = true;
        settings.textAlpha = 1.0f;
        settings.showUnit = true;
        settings.outlineEnabled = true;
        settings.outlineThickness = 1.0f;
        settings.outlineAlpha = 0.90f;
        settings.outlineColor = {0, 0, 0};
        settings.shadowEnabled = true;
        settings.shadowOffset = 2.0f;
        settings.shadowAlpha = 0.902f;
        settings.shadowColor = {0, 0, 0};
        settings.bgEnabled = false;
        break;

    case HudPreset::MinimalRecording:
        settings.colorMode = static_cast<int>(HudColorMode::Solid);
        settings.baseColor = {255, 255, 255};
        settings.textAlpha = 0.92f;
        settings.showUnit = false;
        settings.shadowEnabled = true;
        settings.shadowOffset = 2.0f;
        settings.shadowAlpha = 0.902f;
        settings.shadowColor = {0, 0, 0};
        settings.outlineEnabled = false;
        settings.bgEnabled = false;
        break;

    case HudPreset::HighContrastBroadcast:
        settings.colorMode = static_cast<int>(HudColorMode::Delta);
        settings.baseColor = {255, 255, 255};
        settings.accelColor = {0x5C, 0xE1, 0xE6};
        settings.decelColor = {0xFF, 0x5A, 0x5A};
        settings.accelThreshold = 1.0f;
        settings.decelThreshold = 1.0f;
        settings.textAlpha = 1.0f;
        settings.showUnit = true;
        settings.bgEnabled = true;
        settings.bgColor = {0x0B, 0x10, 0x18};
        settings.bgAlpha = 0.58f;
        settings.bgPaddingX = 12.0f;
        settings.bgPaddingY = 6.0f;
        settings.bgRounding = 6.0f;
        settings.outlineEnabled = true;
        settings.outlineThickness = 1.0f;
        settings.outlineAlpha = 0.90f;
        settings.outlineColor = {0, 0, 0};
        settings.shadowEnabled = true;
        settings.shadowOffset = 2.0f;
        settings.shadowAlpha = 0.902f;
        settings.shadowColor = {0, 0, 0};
        break;
    }

    NormalizeSettings(settings);
}

} // namespace cssxy

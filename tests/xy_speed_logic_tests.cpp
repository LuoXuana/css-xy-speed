#include "hud_config.hpp"
#include "hud_style.hpp"
#include "speed_processor.hpp"
#include <Windows.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool Near(float a, float b, float eps = 1e-4f) {
    return std::abs(a - b) <= eps;
}

std::filesystem::path MakeTempDir() {
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    const auto dir = std::filesystem::path(temp) /
        (L"css-xy-logic-test-" + std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directories(dir);
    return dir;
}

void TestHexParsingAndFormatting() {
    cssxy::RgbColor c{};
    Require(cssxy::ParseHexColor("FFFFFF", c) && c == cssxy::RgbColor{255, 255, 255}, "plain hex");
    Require(cssxy::ParseHexColor("  #4aDe80 \t\r\n", c) && c == cssxy::RgbColor{0x4A, 0xDE, 0x80},
        "trimmed #RRGGBB case-insensitive");
    Require(cssxy::ParseHexColor(L" #ff5050 ", c) && c == cssxy::RgbColor{255, 80, 80},
        "wide string hex parsing");
    Require(!cssxy::ParseHexColor("", c), "empty hex rejected");
    Require(!cssxy::ParseHexColor("#", c), "hash-only rejected");
    Require(!cssxy::ParseHexColor("#FFF", c), "short hex rejected");
    Require(!cssxy::ParseHexColor("1234567", c), "long hex rejected");
    Require(!cssxy::ParseHexColor("##123456", c), "double hash rejected");
    Require(!cssxy::ParseHexColor("#12345G", c), "non-hex digit rejected");
    Require(!cssxy::ParseHexColor("123456 junk", c), "trailing junk rejected");
    Require(cssxy::FormatHexColor({0x0C, 0x12, 0xAB}) == "0C12AB", "uppercase hex formatting");

    cssxy::HudLanguage lang = cssxy::HudLanguage::EnUS;
    Require(cssxy::ParseLanguage("zh", lang) && lang == cssxy::HudLanguage::ZhCN, "parse zh");
    Require(cssxy::ParseLanguage("  ZH-CN ", lang) && lang == cssxy::HudLanguage::ZhCN, "parse zh-cn trimmed");
    Require(cssxy::ParseLanguage(L"en-US", lang) && lang == cssxy::HudLanguage::EnUS, "parse wide en-US");
    Require(cssxy::ParseLanguage("0", lang) && lang == cssxy::HudLanguage::ZhCN, "parse 0 as zh");
    Require(cssxy::ParseLanguage("1", lang) && lang == cssxy::HudLanguage::EnUS, "parse 1 as en");
    Require(!cssxy::ParseLanguage("", lang) && !cssxy::ParseLanguage("jp", lang), "reject invalid language");
    Require(std::string(cssxy::FormatLanguage(cssxy::HudLanguage::ZhCN)) == "zh", "format zh");
    Require(std::string(cssxy::FormatLanguage(cssxy::HudLanguage::EnUS)) == "en", "format en");
}

void TestLegacyIniCompatibilityAndNormalization(const std::filesystem::path& dir) {
    // Aggregate ABI lock: brace init of first 4 members must compile.
    static_assert(std::is_aggregate_v<cssxy::HudSettings>);
    cssxy::HudSettings aggregateCheck = {0.5f, 0.5f, 32.0f, 2};
    Require(aggregateCheck.x == 0.5f && aggregateCheck.decimals == 2, "aggregate init works");

    // Missing file returns legacy-parity defaults.
    const auto missing = dir / "nonexistent.ini";
    const auto def = cssxy::LoadSettingsFromIni(missing.wstring());
    Require(Near(def.x, 0.50f) && Near(def.y, 0.72f) && Near(def.size, 32.0f) && def.decimals == 2,
        "default position/font/decimals");
    Require(def.colorMode == 1 && def.baseColor == cssxy::RgbColor{255, 255, 255} &&
        def.accelColor == cssxy::RgbColor{255, 255, 255} &&
        def.decelColor == cssxy::RgbColor{255, 80, 80} &&
        Near(def.decelThreshold, 1.0f) && def.shadowEnabled && Near(def.shadowOffset, 2.0f) &&
        Near(def.shadowAlpha, 0.902f) && !def.outlineEnabled && !def.bgEnabled &&
        Near(def.localSmoothingMs, 0.0f) && Near(def.spectatorWindowMs, 120.0f) &&
        Near(def.spectatorSmoothingMs, 0.0f) && def.showUnit && !def.showPeak && !def.trendIndicator &&
        def.language == static_cast<int>(cssxy::HudLanguage::ZhCN),
        "missing INI produces exact legacy-parity defaults with default Chinese UI");

    // Legacy 4-key INI loads cleanly with zero errors.
    const auto legacyIni = dir / "legacy.ini";
    {
        std::ofstream out(legacyIni);
        out << "[HUD]\nX=0.35\nY=0.80\nFontSize=48\nDecimals=1\n";
    }
    const auto legacy = cssxy::LoadSettingsFromIni(legacyIni.wstring());
    Require(Near(legacy.x, 0.35f) && Near(legacy.y, 0.80f) && Near(legacy.size, 48.0f) && legacy.decimals == 1,
        "legacy 4 keys loaded");
    Require(legacy.colorMode == 1 && legacy.showUnit && !legacy.showPeak &&
        Near(legacy.spectatorWindowMs, 120.0f) && Near(legacy.localSmoothingMs, 0.0f) &&
        legacy.language == static_cast<int>(cssxy::HudLanguage::ZhCN),
        "legacy INI preserves new defaults including default Chinese UI");

    // Per-key fallback for invalid hex and out-of-range values.
    const auto invalidIni = dir / "invalid.ini";
    {
        std::ofstream out(invalidIni);
        out << "[HUD]\n"
            << "BaseColor=not_hex\n"
            << "AccelColor=  #00FF88  \n"
            << "DecelColor=#123\n"
            << "Tier1Speed=500\n"
            << "Tier2Speed=300\n"
            << "Tier3Speed=100\n"
            << "TextAlpha=0.0\n"
            << "ShowUnit=2\n"
            << "FontSize=999\n"
            << "Language=invalid_lang\n";
    }
    const auto sanitized = cssxy::LoadSettingsFromIni(invalidIni.wstring());
    Require(sanitized.language == static_cast<int>(cssxy::HudLanguage::ZhCN), "invalid Language falls back to zh");
    Require(sanitized.baseColor == cssxy::RgbColor{255, 255, 255}, "invalid BaseColor falls back to default");
    Require(sanitized.accelColor == cssxy::RgbColor{0x00, 0xFF, 0x88}, "valid #RRGGBB with whitespace parses");
    Require(sanitized.decelColor == cssxy::RgbColor{255, 80, 80}, "short DecelColor falls back to default");
    Require(Near(sanitized.tier1Speed, 500.0f) && Near(sanitized.tier2Speed, 500.0f) && Near(sanitized.tier3Speed, 500.0f),
        "tier thresholds clamped monotonically");
    Require(Near(sanitized.textAlpha, 0.05f), "TextAlpha clamped to >= 0.05");
    Require(sanitized.showUnit, "invalid bool 2 falls back to default true");
    Require(Near(sanitized.size, 96.0f), "FontSize clamped to 96");

    // NormalizeSettings handles NaN/Inf.
    cssxy::HudSettings extreme{};
    extreme.x = std::numeric_limits<float>::quiet_NaN();
    extreme.tier1Speed = std::numeric_limits<float>::infinity();
    extreme.tier2Speed = -50.0f;
    extreme.tier3Speed = std::numeric_limits<float>::quiet_NaN();
    extreme.localSmoothingMs = -10.0f;
    extreme.spectatorWindowMs = 999.0f;
    extreme.spectatorSmoothingMs = std::numeric_limits<float>::quiet_NaN();
    cssxy::NormalizeSettings(extreme);
    Require(Near(extreme.x, 0.50f), "NaN X falls back");
    Require(Near(extreme.tier1Speed, 250.0f) && Near(extreme.tier2Speed, 250.0f) && Near(extreme.tier3Speed, 800.0f),
        "NaN/Inf tiers normalized monotonically");
    Require(Near(extreme.localSmoothingMs, 0.0f) && Near(extreme.spectatorWindowMs, 500.0f) &&
        Near(extreme.spectatorSmoothingMs, 0.0f), "smoothing parameters clamped/fallback");

    // SavePositionToIni preserves all other keys, and SaveSettingsToIni roundtrips all 40 keys.
    const auto fullIni = dir / "full.ini";
    cssxy::HudSettings custom{};
    custom.x = 0.25f;
    custom.y = 0.60f;
    custom.size = 44.0f;
    custom.decimals = 0;
    custom.alignment = 2;
    custom.showUnit = false;
    custom.colorMode = 2;
    custom.baseColor = {10, 20, 30};
    custom.accelColor = {40, 50, 60};
    custom.decelColor = {70, 80, 90};
    custom.accelThreshold = 2.5f;
    custom.decelThreshold = 3.5f;
    custom.tier1Speed = 300.0f;
    custom.tier2Speed = 600.0f;
    custom.tier3Speed = 950.0f;
    custom.tier1Color = {0x11, 0x22, 0x33};
    custom.tier2Color = {0x44, 0x55, 0x66};
    custom.tier3Color = {0x77, 0x88, 0x99};
    custom.thresholdBlend = true;
    custom.textAlpha = 0.85f;
    custom.shadowEnabled = false;
    custom.shadowOffset = 3.5f;
    custom.shadowAlpha = 0.40f;
    custom.shadowColor = {1, 2, 3};
    custom.outlineEnabled = true;
    custom.outlineThickness = 2.0f;
    custom.outlineAlpha = 0.75f;
    custom.outlineColor = {4, 5, 6};
    custom.bgEnabled = true;
    custom.bgColor = {7, 8, 9};
    custom.bgAlpha = 0.65f;
    custom.bgPaddingX = 18.0f;
    custom.bgPaddingY = 10.0f;
    custom.bgRounding = 12.0f;
    custom.localSmoothingMs = 65.0f;
    custom.spectatorWindowMs = 180.0f;
    custom.spectatorSmoothingMs = 45.0f;
    custom.showPeak = true;
    custom.peakHoldSeconds = 7.5f;
    custom.trendIndicator = true;
    custom.language = static_cast<int>(cssxy::HudLanguage::EnUS);

    bool failed = true;
    Require(cssxy::SaveSettingsToIni(fullIni.wstring(), custom, &failed) && !failed, "save all settings");
    Require(cssxy::SavePositionToIni(fullIni.wstring(), 0.77f, 0.33f), "save position only");
    const auto reloaded = cssxy::LoadSettingsFromIni(fullIni.wstring());
    Require(Near(reloaded.x, 0.77f) && Near(reloaded.y, 0.33f), "saved X/Y updated");
    Require(Near(reloaded.size, 44.0f) && reloaded.decimals == 0 && reloaded.alignment == 2 && !reloaded.showUnit,
        "general settings preserved after SavePositionToIni");
    Require(reloaded.colorMode == 2 && reloaded.baseColor == custom.baseColor &&
        reloaded.accelColor == custom.accelColor && reloaded.decelColor == custom.decelColor &&
        Near(reloaded.accelThreshold, 2.5f) && Near(reloaded.decelThreshold, 3.5f),
        "color settings roundtrip");
    Require(Near(reloaded.tier1Speed, 300.0f) && Near(reloaded.tier2Speed, 600.0f) && Near(reloaded.tier3Speed, 950.0f) &&
        reloaded.tier1Color == custom.tier1Color && reloaded.tier2Color == custom.tier2Color &&
        reloaded.tier3Color == custom.tier3Color && reloaded.thresholdBlend,
        "tier settings roundtrip");
    Require(Near(reloaded.textAlpha, 0.85f) && !reloaded.shadowEnabled && Near(reloaded.shadowOffset, 3.5f) &&
        Near(reloaded.shadowAlpha, 0.40f) && reloaded.shadowColor == custom.shadowColor &&
        reloaded.outlineEnabled && Near(reloaded.outlineThickness, 2.0f) &&
        Near(reloaded.outlineAlpha, 0.75f) && reloaded.outlineColor == custom.outlineColor,
        "shadow/outline settings roundtrip");
    Require(reloaded.bgEnabled && reloaded.bgColor == custom.bgColor && Near(reloaded.bgAlpha, 0.65f) &&
        Near(reloaded.bgPaddingX, 18.0f) && Near(reloaded.bgPaddingY, 10.0f) && Near(reloaded.bgRounding, 12.0f),
        "background settings roundtrip");
    Require(Near(reloaded.localSmoothingMs, 65.0f) && Near(reloaded.spectatorWindowMs, 180.0f) &&
        Near(reloaded.spectatorSmoothingMs, 45.0f) && reloaded.showPeak &&
        Near(reloaded.peakHoldSeconds, 7.5f) && reloaded.trendIndicator &&
        reloaded.language == static_cast<int>(cssxy::HudLanguage::EnUS),
        "smoothing, language, and extra settings roundtrip");

    std::filesystem::remove(legacyIni);
    std::filesystem::remove(invalidIni);
    std::filesystem::remove(fullIni);
}

void TestHudStyleAndPresets() {
    cssxy::HudSettings s{};
    // Legacy default shadow color check: IM_COL32(0, 0, 0, 230)
    Require(cssxy::ResolveShadowColor(s) == cssxy::PackAbgr(0, 0, 0, 230),
        "default shadow matches legacy IM_COL32(0,0,0,230)");

    // Solid mode
    s.colorMode = static_cast<int>(cssxy::HudColorMode::Solid);
    s.baseColor = {10, 20, 30};
    s.textAlpha = 0.5f;
    const auto expectedAlpha = static_cast<std::uint8_t>(std::lround(0.5f * 255.0f));
    Require(cssxy::ResolveHudColor(s, {500.0f, -50.0f, true, true}) ==
        cssxy::PackAbgr(10, 20, 30, expectedAlpha), "solid mode ignores delta and applies alpha");

    // Delta mode
    s.colorMode = static_cast<int>(cssxy::HudColorMode::Delta);
    s.textAlpha = 1.0f;
    s.baseColor = {255, 255, 255};
    s.accelColor = {0, 255, 0};
    s.decelColor = {255, 0, 0};
    s.accelThreshold = 1.0f;
    s.decelThreshold = 1.0f;
    Require(cssxy::ResolveHudColor(s, {300.0f, -1.0f, true, true}) == cssxy::PackAbgr(255, 0, 0, 255),
        "delta <= -decelThreshold resolves decel color");
    Require(cssxy::ResolveHudColor(s, {300.0f, 1.0f, true, true}) == cssxy::PackAbgr(0, 255, 0, 255),
        "delta >= accelThreshold resolves accel color");
    Require(cssxy::ResolveHudColor(s, {300.0f, 0.5f, true, true}) == cssxy::PackAbgr(255, 255, 255, 255),
        "delta inside deadband resolves base color");
    Require(cssxy::ResolveHudColor(s, {300.0f, -5.0f, true, false}) == cssxy::PackAbgr(255, 255, 255, 255),
        "missing delta resolves steady/base color");
    s.accelThreshold = 0.0f;
    s.decelThreshold = 0.0f;
    Require(cssxy::ClassifyTrend(s, {300.0f, 0.0f, true, true}) == cssxy::TrendState::Steady,
        "zero thresholds with zero delta is steady");
    Require(cssxy::ClassifyTrend(s, {300.0f, -0.01f, true, true}) == cssxy::TrendState::Decelerating,
        "zero thresholds with negative delta is decelerating");
    Require(cssxy::ClassifyTrend(s, {300.0f, 0.01f, true, true}) == cssxy::TrendState::Accelerating,
        "zero thresholds with positive delta is accelerating");

    // Threshold discrete mode + collision tie-breaking
    s.colorMode = static_cast<int>(cssxy::HudColorMode::Threshold);
    s.thresholdBlend = false;
    s.tier1Speed = 250.0f;
    s.tier2Speed = 450.0f;
    s.tier3Speed = 800.0f;
    s.baseColor = {0, 0, 0};
    s.tier1Color = {0, 0, 255};
    s.tier2Color = {0, 255, 0};
    s.tier3Color = {255, 0, 0};
    Require(cssxy::ResolveHudColor(s, {249.9f, 0.0f, true, false}) == cssxy::PackAbgr(0, 0, 0, 255), "below t1");
    Require(cssxy::ResolveHudColor(s, {250.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 0, 255, 255), "at t1");
    Require(cssxy::ResolveHudColor(s, {450.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 255, 0, 255), "at t2");
    Require(cssxy::ResolveHudColor(s, {800.0f, 0.0f, true, false}) == cssxy::PackAbgr(255, 0, 0, 255), "at t3");
    Require(cssxy::ResolveHudColor(s, {900.0f, 0.0f, false, false}) == cssxy::PackAbgr(0, 0, 0, 255),
        "invalid speed falls back to BaseColor");

    // Collided tiers (t1 == t2 == 400, t3 == 800) -> 400 picks Tier2Color; all equal -> Tier3Color.
    s.tier1Speed = 400.0f;
    s.tier2Speed = 400.0f;
    s.tier3Speed = 800.0f;
    Require(cssxy::ResolveHudColor(s, {400.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 255, 0, 255),
        "tier1==tier2 picks tier2");
    s.tier3Speed = 400.0f;
    Require(cssxy::ResolveHudColor(s, {400.0f, 0.0f, true, false}) == cssxy::PackAbgr(255, 0, 0, 255),
        "tier1==tier2==tier3 picks tier3");

    // Threshold continuous 4-stop blend
    s.thresholdBlend = true;
    s.tier1Speed = 200.0f;
    s.tier2Speed = 400.0f;
    s.tier3Speed = 800.0f;
    s.baseColor = {0, 0, 0};
    s.tier1Color = {0, 0, 200};
    s.tier2Color = {0, 200, 200};
    s.tier3Color = {200, 200, 200};
    Require(cssxy::ResolveHudColor(s, {0.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 0, 0, 255), "blend at 0");
    Require(cssxy::ResolveHudColor(s, {100.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 0, 100, 255),
        "blend midpoint Base..Tier1");
    Require(cssxy::ResolveHudColor(s, {300.0f, 0.0f, true, false}) == cssxy::PackAbgr(0, 100, 200, 255),
        "blend midpoint Tier1..Tier2");
    Require(cssxy::ResolveHudColor(s, {600.0f, 0.0f, true, false}) == cssxy::PackAbgr(100, 200, 200, 255),
        "blend midpoint Tier2..Tier3");
    Require(cssxy::ResolveHudColor(s, {1000.0f, 0.0f, true, false}) == cssxy::PackAbgr(200, 200, 200, 255),
        "blend above Tier3");

    // Alpha multiplication for outline/shadow vs background
    s.textAlpha = 0.5f;
    s.outlineAlpha = 0.8f;
    s.outlineColor = {10, 20, 30};
    s.shadowAlpha = 0.6f;
    s.shadowColor = {40, 50, 60};
    s.bgAlpha = 0.5f;
    s.bgColor = {70, 80, 90};
    Require(cssxy::ResolveOutlineColor(s) == cssxy::PackAbgr(10, 20, 30, 102), "outline alpha * textAlpha");
    Require(cssxy::ResolveShadowColor(s) == cssxy::PackAbgr(40, 50, 60, 77), "shadow alpha * textAlpha");
    Require(cssxy::ResolveBgColor(s) == cssxy::PackAbgr(70, 80, 90, 128), "bg uses BgAlpha directly");

    // Presets preserve position, size, decimals, and smoothing settings
    Require(cssxy::PresetCount() == 5, "5 presets defined");
    for (int i = 0; i < cssxy::PresetCount(); ++i) {
        Require(cssxy::PresetName(i) != nullptr && cssxy::PresetName(i)[0] != '\0', "preset has non-empty name");
        Require(cssxy::PresetName(i, cssxy::HudLanguage::ZhCN) != nullptr &&
                cssxy::PresetName(i, cssxy::HudLanguage::ZhCN)[0] != '\0', "preset has non-empty zh name");
        Require(std::string(cssxy::PresetName(i, cssxy::HudLanguage::ZhCN)) !=
                std::string(cssxy::PresetName(i, cssxy::HudLanguage::EnUS)), "zh and en preset names differ");
        cssxy::HudSettings p{};
        p.language = static_cast<int>(cssxy::HudLanguage::EnUS);
        p.x = 0.12f;
        p.y = 0.34f;
        p.size = 42.0f;
        p.decimals = 1;
        p.localSmoothingMs = 75.0f;
        p.spectatorWindowMs = 200.0f;
        p.spectatorSmoothingMs = 90.0f;
        cssxy::ApplyPreset(p, static_cast<cssxy::HudPreset>(i));
        Require(Near(p.x, 0.12f) && Near(p.y, 0.34f) && Near(p.size, 42.0f) && p.decimals == 1,
            "preset preserves position/size/decimals");
        Require(Near(p.localSmoothingMs, 75.0f) && Near(p.spectatorWindowMs, 200.0f) &&
            Near(p.spectatorSmoothingMs, 90.0f) &&
            p.language == static_cast<int>(cssxy::HudLanguage::EnUS), "preset preserves smoothing and language settings");
    }
}

void TestSpeedProcessor() {
    const cssxy::HudSettings legacy{};
    cssxy::SpeedProcessor proc;

    // 1. Default raw parity with legacy TrackPhysicsSample + SpeedColor.
    auto snap = proc.Update({1000.0f, 100.0, cssxy::noObserverTarget, 1000}, 1000, legacy);
    Require(snap.valid && snap.smoothedXY == 1000.0f && !snap.hasDelta && snap.trend == cssxy::TrendState::Steady,
        "first sample is valid and steady");

    snap = proc.Update({999.5f, 101.0, cssxy::noObserverTarget, 1010}, 1010, legacy);
    Require(snap.hasDelta && snap.trend == cssxy::TrendState::Steady, "loss < 1 u/s stays steady");

    snap = proc.Update({998.5f, 102.0, cssxy::noObserverTarget, 1020}, 1020, legacy);
    Require(snap.hasDelta && snap.trend == cssxy::TrendState::Decelerating &&
        cssxy::ResolveHudColor(legacy, snap.ToVisualState()) == cssxy::PackAbgr(255, 80, 80, 255),
        "loss of 1 u/s turns legacy red");

    // Repeated callbacks in same tick preserve decelerating state.
    for (ULONGLONG t = 1021; t < 1030; ++t) {
        snap = proc.Update({998.5f, 102.0, cssxy::noObserverTarget, t}, t, legacy);
        Require(snap.trend == cssxy::TrendState::Decelerating, "same-tick callbacks preserve decelerating trend");
    }

    snap = proc.Update({998.5f, 103.0, cssxy::noObserverTarget, 1030}, 1030, legacy);
    Require(snap.trend == cssxy::TrendState::Steady, "next tick equal speed returns steady");

    // 2. Local EMA smoothing + step-gating.
    cssxy::HudSettings smoothLocal{};
    smoothLocal.localSmoothingMs = 100.0f;
    proc.Reset();
    snap = proc.Update({0.0f, 1.0, cssxy::noObserverTarget, 1000}, 1000, smoothLocal);
    Require(Near(snap.smoothedXY, 0.0f), "EMA snaps on initial sample");

    snap = proc.Update({500.0f, 2.0, cssxy::noObserverTarget, 1015}, 1015, smoothLocal);
    const float afterStep2 = snap.smoothedXY;
    Require(afterStep2 > 0.0f && afterStep2 < 500.0f, "EMA smoothly steps toward 500");

    // Repeated same-tick call does NOT over-smooth.
    const auto repeated = proc.Update({500.0f, 2.0, cssxy::noObserverTarget, 1020}, 1020, smoothLocal);
    Require(repeated.smoothedXY == afterStep2, "same-tick call retains smoothedXY");

    // dt = 0 on advancing tick does not NaN or blow up.
    const auto zeroDt = proc.Update({500.0f, 3.0, cssxy::noObserverTarget, 1015}, 1015, smoothLocal);
    Require(std::isfinite(zeroDt.smoothedXY) && zeroDt.smoothedXY > afterStep2, "dt=0 advancing tick clamped safely");

    // 3. Spectator post-window EMA smoothing.
    cssxy::HudSettings smoothSpec{};
    smoothSpec.spectatorSmoothingMs = 150.0f;
    proc.Reset();
    snap = proc.Update({200.0f, 1.0, 21, 2000}, 2000, smoothSpec);
    Require(Near(snap.smoothedXY, 200.0f), "spectator EMA snaps on first sample");
    snap = proc.Update({400.0f, 1.125, 21, 2125}, 2125, smoothSpec);
    Require(snap.smoothedXY > 200.0f && snap.smoothedXY < 400.0f, "spectator EMA smooths across sim steps");
    const float specStep2 = snap.smoothedXY;
    snap = proc.Update({400.0f, 1.125, 21, 2140}, 2140, smoothSpec);
    Require(snap.smoothedXY == specStep2, "duplicate spectator sim step does not over-smooth");

    // 4. Extreme/NaN/Inf smoothing values + discontinuity & peak resets.
    cssxy::HudSettings extreme{};
    extreme.localSmoothingMs = std::numeric_limits<float>::quiet_NaN();
    extreme.spectatorSmoothingMs = -50.0f;
    extreme.showPeak = true;
    extreme.peakHoldSeconds = 2.0f;
    proc.Reset();
    snap = proc.Update({300.0f, 10.0, cssxy::noObserverTarget, 3000}, 3000, extreme);
    Require(Near(snap.smoothedXY, 300.0f) && snap.hasPeak && Near(snap.peakXY, 300.0f),
        "NaN smoothing falls back to 0 and initializes peak");
    snap = proc.Update({600.0f, 11.0, cssxy::noObserverTarget, 3015}, 3015, extreme);
    Require(Near(snap.peakXY, 600.0f), "higher speed raises peak");
    snap = proc.Update({250.0f, 12.0, cssxy::noObserverTarget, 3500}, 3500, extreme);
    Require(Near(snap.peakXY, 600.0f), "peak holds within 2s window");
    // Step continuously in <=500ms increments up to >2s after 3015 (5016ms)
    snap = proc.Update({250.0f, 13.0, cssxy::noObserverTarget, 4000}, 4000, extreme);
    snap = proc.Update({250.0f, 14.0, cssxy::noObserverTarget, 4500}, 4500, extreme);
    snap = proc.Update({250.0f, 15.0, cssxy::noObserverTarget, 5000}, 5000, extreme);
    Require(Near(snap.peakXY, 600.0f), "peak still held at <= 2000ms elapsed");
    snap = proc.Update({250.0f, 16.0, cssxy::noObserverTarget, 5100}, 5100, extreme);
    Require(Near(snap.peakXY, 250.0f), "peak resets after hold window expires");

    // Sticky peak (peakHoldSeconds == 0) + manual ResetPeak + target switch/gap/rollback resets.
    extreme.peakHoldSeconds = 0.0f;
    snap = proc.Update({700.0f, 17.0, cssxy::noObserverTarget, 5120}, 5120, extreme);
    snap = proc.Update({100.0f, 18.0, cssxy::noObserverTarget, 5500}, 5500, extreme);
    snap = proc.Update({100.0f, 19.0, cssxy::noObserverTarget, 5900}, 5900, extreme);
    snap = proc.Update({100.0f, 20.0, cssxy::noObserverTarget, 6300}, 6300, extreme);
    Require(Near(snap.peakXY, 700.0f), "sticky peak remains 700");
    proc.ResetPeak();
    Require(!proc.Current().hasPeak, "ResetPeak clears current peak");
    snap = proc.Update({150.0f, 21.0, cssxy::noObserverTarget, 6320}, 6320, extreme);
    Require(snap.hasPeak && Near(snap.peakXY, 150.0f), "peak restarts after ResetPeak");

    // Target switch resets delta & peak.
    snap = proc.Update({400.0f, 22.0, 21, 6340}, 6340, extreme);
    Require(!snap.hasDelta && Near(snap.peakXY, 400.0f), "target switch resets baseline and peak");

    // >500ms gap resets delta & peak.
    snap = proc.Update({500.0f, 23.0, 21, 6350}, 6350, extreme);
    Require(snap.hasDelta && Near(snap.peakXY, 500.0f), "peak reaches 500");
    snap = proc.Update({200.0f, 24.0, 21, 7000}, 7000, extreme);
    Require(!snap.hasDelta && Near(snap.peakXY, 200.0f), "gap >500ms resets baseline and peak");

    // Tick rollback resets delta & peak.
    snap = proc.Update({450.0f, 25.0, 21, 7020}, 7020, extreme);
    Require(snap.hasDelta && Near(snap.peakXY, 450.0f), "advancing step sets 450 peak");
    snap = proc.Update({120.0f, 10.0, 21, 7040}, 7040, extreme);
    Require(!snap.hasDelta && Near(snap.peakXY, 120.0f), "step rollback resets baseline and peak");

    // Stale reading (now - receivedAt > 500) invalidates state & resets peak.
    snap = proc.Update({120.0f, 11.0, 21, 7060}, 7600, extreme);
    Require(!snap.valid && !snap.hasPeak && !snap.hasDelta, "stale reading resets validity and peak");

    // IsFresh helper check.
    snap = proc.Update({200.0f, 12.0, 21, 8000}, 8000, extreme);
    Require(snap.IsFresh(8500) && !snap.IsFresh(8501), "IsFresh enforces 500ms timeout");
}

} // namespace

int main() {
    std::filesystem::path dir;
    try {
        dir = MakeTempDir();
        TestHexParsingAndFormatting();
        TestLegacyIniCompatibilityAndNormalization(dir);
        TestHudStyleAndPresets();
        TestSpeedProcessor();
        std::filesystem::remove_all(dir);
        std::cout << "PASS: hud_config, hud_style, and speed_processor unit tests\n";
        return 0;
    } catch (const std::exception& error) {
        if (!dir.empty()) {
            std::error_code ec;
            std::filesystem::remove_all(dir, ec);
        }
        std::cerr << error.what() << '\n';
        return 1;
    }
}

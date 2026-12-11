#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace cssxy {

struct RgbColor {
    std::uint8_t r{};
    std::uint8_t g{};
    std::uint8_t b{};

    constexpr bool operator==(const RgbColor&) const = default;
};

enum class HudAlignment : int {
    Center = 0,
    Left = 1,
    Right = 2,
};

enum class HudColorMode : int {
    Solid = 0,
    Delta = 1,
    Threshold = 2,
};

enum class HudLanguage : int {
    ZhCN = 0,
    EnUS = 1,
};

// Aggregate ABI lock: no user-declared constructors, and the first 4 public
// members must remain {x, y, size, decimals} for backward-compatible tests.
struct HudSettings {
    float x = 0.50f;
    float y = 0.72f;
    float size = 32.f;
    int decimals = 2;

    int alignment = 0; // 0=Center, 1=Left, 2=Right
    bool showUnit = true;

    int colorMode = 1; // 0=Solid, 1=Delta, 2=Threshold
    RgbColor baseColor{255, 255, 255};
    RgbColor accelColor{255, 255, 255};
    RgbColor decelColor{255, 80, 80};
    float accelThreshold = 1.0f;
    float decelThreshold = 1.0f;

    float tier1Speed = 250.0f;
    float tier2Speed = 450.0f;
    float tier3Speed = 800.0f;
    RgbColor tier1Color{0x5C, 0xE1, 0xE6};
    RgbColor tier2Color{0x7C, 0xFF, 0x6B};
    RgbColor tier3Color{0xFF, 0xB8, 0x4D};
    bool thresholdBlend = false;

    float textAlpha = 1.0f;

    bool shadowEnabled = true;
    float shadowOffset = 2.0f;
    float shadowAlpha = 0.902f;
    RgbColor shadowColor{0, 0, 0};

    bool outlineEnabled = false;
    float outlineThickness = 1.0f;
    float outlineAlpha = 0.90f;
    RgbColor outlineColor{0, 0, 0};

    bool bgEnabled = false;
    RgbColor bgColor{0x0C, 0x12, 0x1C};
    float bgAlpha = 0.55f;
    float bgPaddingX = 12.0f;
    float bgPaddingY = 6.0f;
    float bgRounding = 6.0f;

    float localSmoothingMs = 0.0f;
    float spectatorWindowMs = 120.0f;
    float spectatorSmoothingMs = 0.0f;

    bool showPeak = false;
    float peakHoldSeconds = 3.0f;
    bool trendIndicator = false;

    int language = 0; // 0=zh (default), 1=en
};

bool ParseHexColor(std::string_view text, RgbColor& out);
bool ParseHexColor(std::wstring_view text, RgbColor& out);
std::string FormatHexColor(RgbColor color);
std::wstring FormatHexColorW(RgbColor color);

bool ParseLanguage(std::string_view text, HudLanguage& out);
bool ParseLanguage(std::wstring_view text, HudLanguage& out);
const char* FormatLanguage(HudLanguage language);
const wchar_t* FormatLanguageW(HudLanguage language);

void NormalizeSettings(HudSettings& settings);
HudSettings LoadSettingsFromIni(const std::wstring& path);
bool SavePositionToIni(const std::wstring& path, float x, float y);
bool SaveSettingsToIni(const std::wstring& path, const HudSettings& settings, bool* anyWriteFailed = nullptr);

} // namespace cssxy

#include "hud_config.hpp"
#include <Windows.h>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

namespace cssxy {
namespace {

bool IsAsciiSpace(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\v' || ch == '\f';
}

bool IsAsciiSpaceW(wchar_t ch) {
    return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n' || ch == L'\v' || ch == L'\f';
}

int HexDigitValue(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return 10 + (ch - 'a');
    if (ch >= 'A' && ch <= 'F') return 10 + (ch - 'A');
    return -1;
}

std::string_view TrimAscii(std::string_view text) {
    while (!text.empty() && IsAsciiSpace(text.front())) text.remove_prefix(1);
    while (!text.empty() && IsAsciiSpace(text.back())) text.remove_suffix(1);
    return text;
}

std::wstring_view TrimAsciiW(std::wstring_view text) {
    while (!text.empty() && IsAsciiSpaceW(text.front())) text.remove_prefix(1);
    while (!text.empty() && IsAsciiSpaceW(text.back())) text.remove_suffix(1);
    return text;
}

float SanitizeFloat(float value, float fallback, float minimum, float maximum) {
    if (!std::isfinite(value)) return fallback;
    return std::clamp(value, minimum, maximum);
}

int SanitizeInt(int value, int minimum, int maximum) {
    return std::clamp(value, minimum, maximum);
}

std::wstring ReadIniRaw(const std::wstring& path, const wchar_t* key) {
    wchar_t buffer[128]{};
    const DWORD count = GetPrivateProfileStringW(L"HUD", key, L"", buffer, 128, path.c_str());
    return std::wstring(buffer, count);
}

float ReadIniFloat(const std::wstring& path, const wchar_t* key, float fallback, float minimum, float maximum) {
    const std::wstring raw = ReadIniRaw(path, key);
    const std::wstring_view trimmed = TrimAsciiW(raw);
    if (trimmed.empty()) return fallback;
    std::wstring copy(trimmed);
    wchar_t* end = nullptr;
    errno = 0;
    const float value = std::wcstof(copy.c_str(), &end);
    if (errno == ERANGE || end == copy.c_str() || !end || *end != L'\0' || !std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, minimum, maximum);
}

int ReadIniInt(const std::wstring& path, const wchar_t* key, int fallback, int minimum, int maximum) {
    const std::wstring raw = ReadIniRaw(path, key);
    const std::wstring_view trimmed = TrimAsciiW(raw);
    if (trimmed.empty()) return fallback;
    std::wstring copy(trimmed);
    wchar_t* end = nullptr;
    errno = 0;
    const long value = std::wcstol(copy.c_str(), &end, 10);
    if (errno == ERANGE || end == copy.c_str() || !end || *end != L'\0') {
        return fallback;
    }
    return static_cast<int>(std::clamp<long>(value, minimum, maximum));
}

bool ReadIniBool(const std::wstring& path, const wchar_t* key, bool fallback) {
    const std::wstring raw = ReadIniRaw(path, key);
    const std::wstring_view trimmed = TrimAsciiW(raw);
    if (trimmed.empty()) return fallback;
    std::wstring copy(trimmed);
    wchar_t* end = nullptr;
    errno = 0;
    const long value = std::wcstol(copy.c_str(), &end, 10);
    if (errno == ERANGE || end == copy.c_str() || !end || *end != L'\0') {
        return fallback;
    }
    if (value == 0) return false;
    if (value == 1) return true;
    return fallback;
}

RgbColor ReadIniColor(const std::wstring& path, const wchar_t* key, RgbColor fallback) {
    const std::wstring raw = ReadIniRaw(path, key);
    RgbColor parsed{};
    return ParseHexColor(raw, parsed) ? parsed : fallback;
}

int ReadIniLanguage(const std::wstring& path, const wchar_t* key, int fallback) {
    const std::wstring raw = ReadIniRaw(path, key);
    HudLanguage parsed{};
    return ParseLanguage(raw, parsed) ? static_cast<int>(parsed) : fallback;
}

bool WriteIniString(const std::wstring& path, const wchar_t* key, const wchar_t* value) {
    return WritePrivateProfileStringW(L"HUD", key, value, path.c_str()) != FALSE;
}

bool WriteIniFloat(const std::wstring& path, const wchar_t* key, float value, const wchar_t* format) {
    wchar_t buffer[64]{};
    swprintf_s(buffer, format, value);
    return WriteIniString(path, key, buffer);
}

bool WriteIniInt(const std::wstring& path, const wchar_t* key, int value) {
    wchar_t buffer[32]{};
    swprintf_s(buffer, L"%d", value);
    return WriteIniString(path, key, buffer);
}

bool WriteIniBool(const std::wstring& path, const wchar_t* key, bool value) {
    return WriteIniString(path, key, value ? L"1" : L"0");
}

bool WriteIniColor(const std::wstring& path, const wchar_t* key, RgbColor color) {
    const std::wstring hex = FormatHexColorW(color);
    return WriteIniString(path, key, hex.c_str());
}

} // namespace

bool ParseHexColor(std::string_view text, RgbColor& out) {
    text = TrimAscii(text);
    if (!text.empty() && text.front() == '#') {
        text.remove_prefix(1);
    }
    if (text.size() != 6) return false;
    int digits[6]{};
    for (std::size_t i = 0; i < 6; ++i) {
        digits[i] = HexDigitValue(text[i]);
        if (digits[i] < 0) return false;
    }
    out.r = static_cast<std::uint8_t>((digits[0] << 4) | digits[1]);
    out.g = static_cast<std::uint8_t>((digits[2] << 4) | digits[3]);
    out.b = static_cast<std::uint8_t>((digits[4] << 4) | digits[5]);
    return true;
}

bool ParseHexColor(std::wstring_view text, RgbColor& out) {
    text = TrimAsciiW(text);
    if (!text.empty() && text.front() == L'#') {
        text.remove_prefix(1);
    }
    if (text.size() != 6) return false;
    char ascii[7]{};
    for (std::size_t i = 0; i < 6; ++i) {
        if (text[i] > 0x7F) return false;
        ascii[i] = static_cast<char>(text[i]);
    }
    return ParseHexColor(std::string_view(ascii, 6), out);
}

std::string FormatHexColor(RgbColor color) {
    char buffer[8]{};
    std::snprintf(buffer, sizeof(buffer), "%02X%02X%02X", color.r, color.g, color.b);
    return std::string(buffer, 6);
}

std::wstring FormatHexColorW(RgbColor color) {
    wchar_t buffer[8]{};
    swprintf_s(buffer, L"%02X%02X%02X", color.r, color.g, color.b);
    return std::wstring(buffer, 6);
}

bool ParseLanguage(std::string_view text, HudLanguage& out) {
    text = TrimAscii(text);
    if (text.empty()) return false;
    std::string lower;
    lower.reserve(text.size());
    for (char ch : text) {
        if (ch >= 'A' && ch <= 'Z') {
            lower.push_back(static_cast<char>(ch - 'A' + 'a'));
        } else {
            lower.push_back(ch);
        }
    }
    if (lower == "zh" || lower == "zh-cn" || lower == "zh_cn" || lower == "cn" ||
        lower == "chinese" || lower == "0") {
        out = HudLanguage::ZhCN;
        return true;
    }
    if (lower == "en" || lower == "en-us" || lower == "en_us" || lower == "english" || lower == "1") {
        out = HudLanguage::EnUS;
        return true;
    }
    return false;
}

bool ParseLanguage(std::wstring_view text, HudLanguage& out) {
    text = TrimAsciiW(text);
    if (text.empty()) return false;
    std::string ascii;
    ascii.reserve(text.size());
    for (wchar_t ch : text) {
        if (ch > 0x7F) return false;
        ascii.push_back(static_cast<char>(ch));
    }
    return ParseLanguage(std::string_view(ascii), out);
}

const char* FormatLanguage(HudLanguage language) {
    return language == HudLanguage::EnUS ? "en" : "zh";
}

const wchar_t* FormatLanguageW(HudLanguage language) {
    return language == HudLanguage::EnUS ? L"en" : L"zh";
}

void NormalizeSettings(HudSettings& settings) {
    const HudSettings defaults{};
    settings.x = SanitizeFloat(settings.x, defaults.x, 0.0f, 1.0f);
    settings.y = SanitizeFloat(settings.y, defaults.y, 0.0f, 1.0f);
    settings.size = SanitizeFloat(settings.size, defaults.size, 12.0f, 96.0f);
    settings.decimals = SanitizeInt(settings.decimals, 0, 2);

    settings.alignment = SanitizeInt(settings.alignment, 0, 2);
    settings.colorMode = SanitizeInt(settings.colorMode, 0, 2);

    settings.accelThreshold = SanitizeFloat(settings.accelThreshold, defaults.accelThreshold, 0.0f, 500.0f);
    settings.decelThreshold = SanitizeFloat(settings.decelThreshold, defaults.decelThreshold, 0.0f, 500.0f);

    settings.tier1Speed = SanitizeFloat(settings.tier1Speed, defaults.tier1Speed, 0.0f, 10000.0f);
    settings.tier2Speed = SanitizeFloat(settings.tier2Speed, defaults.tier2Speed, 0.0f, 10000.0f);
    settings.tier3Speed = SanitizeFloat(settings.tier3Speed, defaults.tier3Speed, 0.0f, 10000.0f);
    settings.tier2Speed = std::max(settings.tier2Speed, settings.tier1Speed);
    settings.tier3Speed = std::max(settings.tier3Speed, settings.tier2Speed);

    settings.textAlpha = SanitizeFloat(settings.textAlpha, defaults.textAlpha, 0.05f, 1.0f);

    settings.shadowOffset = SanitizeFloat(settings.shadowOffset, defaults.shadowOffset, 0.5f, 6.0f);
    settings.shadowAlpha = SanitizeFloat(settings.shadowAlpha, defaults.shadowAlpha, 0.0f, 1.0f);

    settings.outlineThickness = SanitizeFloat(settings.outlineThickness, defaults.outlineThickness, 1.0f, 3.0f);
    settings.outlineAlpha = SanitizeFloat(settings.outlineAlpha, defaults.outlineAlpha, 0.0f, 1.0f);

    settings.bgAlpha = SanitizeFloat(settings.bgAlpha, defaults.bgAlpha, 0.0f, 1.0f);
    settings.bgPaddingX = SanitizeFloat(settings.bgPaddingX, defaults.bgPaddingX, 2.0f, 32.0f);
    settings.bgPaddingY = SanitizeFloat(settings.bgPaddingY, defaults.bgPaddingY, 2.0f, 24.0f);
    settings.bgRounding = SanitizeFloat(settings.bgRounding, defaults.bgRounding, 0.0f, 24.0f);

    settings.localSmoothingMs = SanitizeFloat(settings.localSmoothingMs, defaults.localSmoothingMs, 0.0f, 500.0f);
    settings.spectatorWindowMs = SanitizeFloat(settings.spectatorWindowMs, defaults.spectatorWindowMs, 0.0f, 500.0f);
    settings.spectatorSmoothingMs = SanitizeFloat(settings.spectatorSmoothingMs, defaults.spectatorSmoothingMs, 0.0f, 500.0f);

    settings.peakHoldSeconds = SanitizeFloat(settings.peakHoldSeconds, defaults.peakHoldSeconds, 0.0f, 30.0f);
    settings.language = SanitizeInt(settings.language, 0, 1);
}

HudSettings LoadSettingsFromIni(const std::wstring& path) {
    HudSettings s{};
    const HudSettings d{};

    s.x = ReadIniFloat(path, L"X", d.x, 0.0f, 1.0f);
    s.y = ReadIniFloat(path, L"Y", d.y, 0.0f, 1.0f);
    s.size = ReadIniFloat(path, L"FontSize", d.size, 12.0f, 96.0f);
    s.decimals = ReadIniInt(path, L"Decimals", d.decimals, 0, 2);

    s.alignment = ReadIniInt(path, L"Alignment", d.alignment, 0, 2);
    s.showUnit = ReadIniBool(path, L"ShowUnit", d.showUnit);

    s.colorMode = ReadIniInt(path, L"ColorMode", d.colorMode, 0, 2);
    s.baseColor = ReadIniColor(path, L"BaseColor", d.baseColor);
    s.accelColor = ReadIniColor(path, L"AccelColor", d.accelColor);
    s.decelColor = ReadIniColor(path, L"DecelColor", d.decelColor);
    s.accelThreshold = ReadIniFloat(path, L"AccelThreshold", d.accelThreshold, 0.0f, 500.0f);
    s.decelThreshold = ReadIniFloat(path, L"DecelThreshold", d.decelThreshold, 0.0f, 500.0f);

    s.tier1Speed = ReadIniFloat(path, L"Tier1Speed", d.tier1Speed, 0.0f, 10000.0f);
    s.tier2Speed = ReadIniFloat(path, L"Tier2Speed", d.tier2Speed, 0.0f, 10000.0f);
    s.tier3Speed = ReadIniFloat(path, L"Tier3Speed", d.tier3Speed, 0.0f, 10000.0f);
    s.tier1Color = ReadIniColor(path, L"Tier1Color", d.tier1Color);
    s.tier2Color = ReadIniColor(path, L"Tier2Color", d.tier2Color);
    s.tier3Color = ReadIniColor(path, L"Tier3Color", d.tier3Color);
    s.thresholdBlend = ReadIniBool(path, L"ThresholdBlend", d.thresholdBlend);

    s.textAlpha = ReadIniFloat(path, L"TextAlpha", d.textAlpha, 0.05f, 1.0f);

    s.shadowEnabled = ReadIniBool(path, L"ShadowEnabled", d.shadowEnabled);
    s.shadowOffset = ReadIniFloat(path, L"ShadowOffset", d.shadowOffset, 0.5f, 6.0f);
    s.shadowAlpha = ReadIniFloat(path, L"ShadowAlpha", d.shadowAlpha, 0.0f, 1.0f);
    s.shadowColor = ReadIniColor(path, L"ShadowColor", d.shadowColor);

    s.outlineEnabled = ReadIniBool(path, L"OutlineEnabled", d.outlineEnabled);
    s.outlineThickness = ReadIniFloat(path, L"OutlineThickness", d.outlineThickness, 1.0f, 3.0f);
    s.outlineAlpha = ReadIniFloat(path, L"OutlineAlpha", d.outlineAlpha, 0.0f, 1.0f);
    s.outlineColor = ReadIniColor(path, L"OutlineColor", d.outlineColor);

    s.bgEnabled = ReadIniBool(path, L"BgEnabled", d.bgEnabled);
    s.bgColor = ReadIniColor(path, L"BgColor", d.bgColor);
    s.bgAlpha = ReadIniFloat(path, L"BgAlpha", d.bgAlpha, 0.0f, 1.0f);
    s.bgPaddingX = ReadIniFloat(path, L"BgPaddingX", d.bgPaddingX, 2.0f, 32.0f);
    s.bgPaddingY = ReadIniFloat(path, L"BgPaddingY", d.bgPaddingY, 2.0f, 24.0f);
    s.bgRounding = ReadIniFloat(path, L"BgRounding", d.bgRounding, 0.0f, 24.0f);

    s.localSmoothingMs = ReadIniFloat(path, L"LocalSmoothingMs", d.localSmoothingMs, 0.0f, 500.0f);
    s.spectatorWindowMs = ReadIniFloat(path, L"SpectatorWindowMs", d.spectatorWindowMs, 0.0f, 500.0f);
    s.spectatorSmoothingMs = ReadIniFloat(path, L"SpectatorSmoothingMs", d.spectatorSmoothingMs, 0.0f, 500.0f);

    s.showPeak = ReadIniBool(path, L"ShowPeak", d.showPeak);
    s.peakHoldSeconds = ReadIniFloat(path, L"PeakHoldSeconds", d.peakHoldSeconds, 0.0f, 30.0f);
    s.trendIndicator = ReadIniBool(path, L"TrendIndicator", d.trendIndicator);
    s.language = ReadIniLanguage(path, L"Language", d.language);

    NormalizeSettings(s);
    return s;
}

bool SavePositionToIni(const std::wstring& path, float x, float y) {
    const HudSettings defaults{};
    const float nx = SanitizeFloat(x, defaults.x, 0.0f, 1.0f);
    const float ny = SanitizeFloat(y, defaults.y, 0.0f, 1.0f);
    const bool xSaved = WriteIniFloat(path, L"X", nx, L"%.6f");
    const bool ySaved = WriteIniFloat(path, L"Y", ny, L"%.6f");
    return xSaved && ySaved;
}

bool SaveSettingsToIni(const std::wstring& path, const HudSettings& settings, bool* anyWriteFailed) {
    HudSettings s = settings;
    NormalizeSettings(s);

    bool ok = true;
    ok = WriteIniFloat(path, L"X", s.x, L"%.6f") && ok;
    ok = WriteIniFloat(path, L"Y", s.y, L"%.6f") && ok;
    ok = WriteIniFloat(path, L"FontSize", s.size, L"%.3f") && ok;
    ok = WriteIniInt(path, L"Decimals", s.decimals) && ok;

    ok = WriteIniInt(path, L"Alignment", s.alignment) && ok;
    ok = WriteIniBool(path, L"ShowUnit", s.showUnit) && ok;

    ok = WriteIniInt(path, L"ColorMode", s.colorMode) && ok;
    ok = WriteIniColor(path, L"BaseColor", s.baseColor) && ok;
    ok = WriteIniColor(path, L"AccelColor", s.accelColor) && ok;
    ok = WriteIniColor(path, L"DecelColor", s.decelColor) && ok;
    ok = WriteIniFloat(path, L"AccelThreshold", s.accelThreshold, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"DecelThreshold", s.decelThreshold, L"%.3f") && ok;

    ok = WriteIniFloat(path, L"Tier1Speed", s.tier1Speed, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"Tier2Speed", s.tier2Speed, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"Tier3Speed", s.tier3Speed, L"%.3f") && ok;
    ok = WriteIniColor(path, L"Tier1Color", s.tier1Color) && ok;
    ok = WriteIniColor(path, L"Tier2Color", s.tier2Color) && ok;
    ok = WriteIniColor(path, L"Tier3Color", s.tier3Color) && ok;
    ok = WriteIniBool(path, L"ThresholdBlend", s.thresholdBlend) && ok;

    ok = WriteIniFloat(path, L"TextAlpha", s.textAlpha, L"%.3f") && ok;

    ok = WriteIniBool(path, L"ShadowEnabled", s.shadowEnabled) && ok;
    ok = WriteIniFloat(path, L"ShadowOffset", s.shadowOffset, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"ShadowAlpha", s.shadowAlpha, L"%.3f") && ok;
    ok = WriteIniColor(path, L"ShadowColor", s.shadowColor) && ok;

    ok = WriteIniBool(path, L"OutlineEnabled", s.outlineEnabled) && ok;
    ok = WriteIniFloat(path, L"OutlineThickness", s.outlineThickness, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"OutlineAlpha", s.outlineAlpha, L"%.3f") && ok;
    ok = WriteIniColor(path, L"OutlineColor", s.outlineColor) && ok;

    ok = WriteIniBool(path, L"BgEnabled", s.bgEnabled) && ok;
    ok = WriteIniColor(path, L"BgColor", s.bgColor) && ok;
    ok = WriteIniFloat(path, L"BgAlpha", s.bgAlpha, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"BgPaddingX", s.bgPaddingX, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"BgPaddingY", s.bgPaddingY, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"BgRounding", s.bgRounding, L"%.3f") && ok;

    ok = WriteIniFloat(path, L"LocalSmoothingMs", s.localSmoothingMs, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"SpectatorWindowMs", s.spectatorWindowMs, L"%.3f") && ok;
    ok = WriteIniFloat(path, L"SpectatorSmoothingMs", s.spectatorSmoothingMs, L"%.3f") && ok;

    ok = WriteIniBool(path, L"ShowPeak", s.showPeak) && ok;
    ok = WriteIniFloat(path, L"PeakHoldSeconds", s.peakHoldSeconds, L"%.3f") && ok;
    ok = WriteIniBool(path, L"TrendIndicator", s.trendIndicator) && ok;
    ok = WriteIniString(path, L"Language", FormatLanguageW(static_cast<HudLanguage>(s.language))) && ok;

    if (anyWriteFailed) {
        *anyWriteFailed = !ok;
    }
    return ok;
}

} // namespace cssxy

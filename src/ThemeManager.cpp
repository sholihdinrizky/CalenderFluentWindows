#include "ThemeManager.h"
#include <dwmapi.h>
#include <algorithm>

namespace CalendarFlyout {

namespace {
    RgbaColor Rgb(int r, int g, int b, float a = 1.0f) {
        return RgbaColor{
            static_cast<float>(r) / 255.0f,
            static_cast<float>(g) / 255.0f,
            static_cast<float>(b) / 255.0f,
            a
        };
    }

    RgbaColor FromColorRef(COLORREF c, float a = 1.0f) {
        return Rgb(GetRValue(c), GetGValue(c), GetBValue(c), a);
    }
}

ThemeManager::ThemeManager() {
    RefreshTheme();
}

void ThemeManager::SetDarkModeOverride(bool isDark) {
    m_hasOverride = true;
    m_overrideDark = isDark;
    RefreshTheme();
}

void ThemeManager::ClearOverride() {
    m_hasOverride = false;
    RefreshTheme();
}

void ThemeManager::RefreshTheme() {
    const bool dark = m_hasOverride ? m_overrideDark : DetectWindowsDarkMode();
    m_colors.isDarkMode = dark;
    m_taskbarDarkMode = m_hasOverride ? m_overrideDark : DetectTaskbarDarkMode();

    const COLORREF rawAccent = DetectWindowsAccentColor();
    const COLORREF accent = dark ? AdjustAccentForDarkGlass(rawAccent) : rawAccent;
    m_colors.accentFill = FromColorRef(accent, 1.0f);
    m_colors.accentText = FromColorRef(CalculateContrastingTextColor(accent), 1.0f);
    m_colors.accentGlow = FromColorRef(accent, dark ? 0.36f : 0.28f);
    m_colors.accentOutline = FromColorRef(accent, dark ? 0.58f : 0.50f);

    if (dark) {
        // Ultra-clear dark Liquid Glass: low tint so real-time blur shines right through
        m_colors.glassTint = Rgb(14, 17, 24, 0.14f);
        m_colors.liquidSheen = Rgb(255, 255, 255, 0.085f);
        m_colors.fallbackSolidBg = Rgb(26, 29, 36, 1.0f);
        m_colors.rimTop = Rgb(255, 255, 255, 0.52f);
        m_colors.rimBottom = Rgb(255, 255, 255, 0.11f);
        m_colors.rimInner = Rgb(255, 255, 255, 0.07f);
        m_colors.spotlight = Rgb(255, 255, 255, 0.085f);
        m_colors.divider = Rgb(255, 255, 255, 0.16f);

        m_colors.textPrimary = Rgb(252, 253, 255, 0.97f);
        m_colors.textSecondary = Rgb(245, 248, 255, 0.68f);
        m_colors.textFaint = Rgb(245, 248, 255, 0.36f);
        m_colors.textFaintHover = Rgb(245, 248, 255, 0.76f);

        m_colors.sundayText = Rgb(255, 132, 132);
        m_colors.sundayHoverFill = Rgb(239, 68, 68, 0.28f);
        m_colors.sundayHoverText = Rgb(255, 180, 180);
        m_colors.holidayDot = Rgb(255, 86, 86);
        m_colors.leaveDot = Rgb(251, 191, 36);
        m_colors.leaveText = Rgb(253, 218, 92);

        m_colors.hoverFill = Rgb(255, 255, 255, 0.13f);
        m_colors.pressedFill = Rgb(255, 255, 255, 0.20f);
        m_colors.selectorIdleFill = Rgb(255, 255, 255, 0.055f);
        m_colors.cardFill = Rgb(255, 255, 255, 0.075f);
        m_colors.segmentTrack = Rgb(0, 0, 0, 0.22f);
        m_colors.todayPillBg = Rgb(255, 255, 255, 0.12f);
        m_colors.chevron = Rgb(252, 253, 255, 0.90f);
        m_colors.exitText = Rgb(255, 145, 145);
    } else {
        // Ultra-clear light Liquid Glass: translucent crystal frost matching Dark Mode clarity
        m_colors.glassTint = Rgb(255, 255, 255, 0.08f);
        m_colors.liquidSheen = Rgb(255, 255, 255, 0.14f);
        m_colors.fallbackSolidBg = Rgb(246, 248, 252, 1.0f);
        m_colors.rimTop = Rgb(255, 255, 255, 0.86f);
        m_colors.rimBottom = Rgb(255, 255, 255, 0.28f);
        m_colors.rimInner = Rgb(15, 23, 42, 0.08f);
        m_colors.spotlight = Rgb(255, 255, 255, 0.26f);
        m_colors.divider = Rgb(12, 18, 32, 0.14f);

        m_colors.textPrimary = Rgb(8, 12, 22, 0.96f);
        m_colors.textSecondary = Rgb(10, 16, 28, 0.72f);
        m_colors.textFaint = Rgb(10, 16, 28, 0.42f);
        m_colors.textFaintHover = Rgb(10, 16, 28, 0.78f);

        m_colors.sundayText = Rgb(204, 28, 36);
        m_colors.sundayHoverFill = Rgb(220, 38, 38, 0.15f);
        m_colors.sundayHoverText = Rgb(168, 18, 22);
        m_colors.holidayDot = Rgb(220, 38, 38);
        m_colors.leaveDot = Rgb(217, 119, 6);
        m_colors.leaveText = Rgb(180, 83, 9);

        m_colors.hoverFill = Rgb(12, 18, 32, 0.08f);
        m_colors.pressedFill = Rgb(12, 18, 32, 0.14f);
        m_colors.selectorIdleFill = Rgb(255, 255, 255, 0.34f);
        m_colors.cardFill = Rgb(255, 255, 255, 0.42f);
        m_colors.segmentTrack = Rgb(12, 18, 32, 0.075f);
        m_colors.todayPillBg = Rgb(255, 255, 255, 0.42f);
        m_colors.chevron = Rgb(10, 16, 28, 0.84f);
        m_colors.exitText = Rgb(196, 43, 28);
    }
}

bool ThemeManager::DetectWindowsDarkMode() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD value = 1;
        DWORD size = sizeof(value);
        LSTATUS st = RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr, reinterpret_cast<LPBYTE>(&value), &size);
        RegCloseKey(hKey);
        if (st == ERROR_SUCCESS) return value == 0;
    }
    return true;
}

bool ThemeManager::DetectTaskbarDarkMode() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD value = 0;
        DWORD size = sizeof(value);
        LSTATUS st = RegQueryValueExW(hKey, L"SystemUsesLightTheme", nullptr, nullptr, reinterpret_cast<LPBYTE>(&value), &size);
        RegCloseKey(hKey);
        if (st == ERROR_SUCCESS) return value == 0;
    }
    return DetectWindowsDarkMode();
}

COLORREF ThemeManager::DetectWindowsAccentColor() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD raw = 0;
        DWORD size = sizeof(raw);
        LSTATUS st = RegQueryValueExW(hKey, L"AccentColor", nullptr, nullptr, reinterpret_cast<LPBYTE>(&raw), &size);
        RegCloseKey(hKey);
        if (st == ERROR_SUCCESS) {
            return RGB(raw & 0xFF, (raw >> 8) & 0xFF, (raw >> 16) & 0xFF);
        }
    }
    DWORD colorization = 0;
    BOOL opaque = FALSE;
    if (SUCCEEDED(DwmGetColorizationColor(&colorization, &opaque))) {
        return RGB((colorization >> 16) & 0xFF, (colorization >> 8) & 0xFF, colorization & 0xFF);
    }
    return RGB(0, 120, 212);
}

COLORREF ThemeManager::AdjustAccentForDarkGlass(COLORREF accent) {
    int r = GetRValue(accent), g = GetGValue(accent), b = GetBValue(accent);
    const double lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
    if (lum < 0.52) {
        const double lift = 0.34;
        r = std::min(255, static_cast<int>(r + (255 - r) * lift));
        g = std::min(255, static_cast<int>(g + (255 - g) * lift));
        b = std::min(255, static_cast<int>(b + (255 - b) * lift));
    }
    return RGB(r, g, b);
}

COLORREF ThemeManager::CalculateContrastingTextColor(COLORREF bg) {
    const double lum = (0.299 * GetRValue(bg) + 0.587 * GetGValue(bg) + 0.114 * GetBValue(bg)) / 255.0;
    return lum > 0.55 ? RGB(12, 20, 32) : RGB(255, 255, 255);
}

} // namespace CalendarFlyout

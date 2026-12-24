#pragma once

#include <windows.h>

namespace CalendarFlyout {

struct RgbaColor {
    float r{0.0f};
    float g{0.0f};
    float b{0.0f};
    float a{1.0f};
};

struct ThemeColors {
    bool isDarkMode{true};

    // Pure macOS-inspired Liquid Glass surface tokens
    RgbaColor glassTint{};
    RgbaColor liquidSheen{};
    RgbaColor fallbackSolidBg{};
    RgbaColor rimTop{};
    RgbaColor rimBottom{};
    RgbaColor rimInner{};
    RgbaColor spotlight{};
    RgbaColor divider{};

    RgbaColor textPrimary{};
    RgbaColor textSecondary{};
    RgbaColor textFaint{};
    RgbaColor textFaintHover{};

    RgbaColor sundayText{};
    RgbaColor sundayHoverFill{};
    RgbaColor sundayHoverText{};
    RgbaColor holidayDot{};
    RgbaColor leaveDot{};
    RgbaColor leaveText{};

    RgbaColor hoverFill{};
    RgbaColor pressedFill{};
    RgbaColor selectorIdleFill{};
    RgbaColor cardFill{};
    RgbaColor segmentTrack{};

    RgbaColor accentFill{};
    RgbaColor accentText{};
    RgbaColor accentGlow{};
    RgbaColor accentOutline{};

    RgbaColor todayPillBg{};
    RgbaColor chevron{};
    RgbaColor exitText{};
};

class ThemeManager {
public:
    ThemeManager();

    void RefreshTheme();
    const ThemeColors& GetColors() const { return m_colors; }
    bool IsDarkMode() const { return m_colors.isDarkMode; }
    bool IsTaskbarDarkMode() const { return m_taskbarDarkMode; }

    // Manual overrides for testing/screenshot verification
    void SetDarkModeOverride(bool isDark);
    void ClearOverride();

private:
    bool DetectWindowsDarkMode();
    bool DetectTaskbarDarkMode();
    COLORREF DetectWindowsAccentColor();
    static COLORREF CalculateContrastingTextColor(COLORREF bg);
    static COLORREF AdjustAccentForDarkGlass(COLORREF accent);

    ThemeColors m_colors;
    bool m_taskbarDarkMode{true};
    bool m_hasOverride{false};
    bool m_overrideDark{true};
};

} // namespace CalendarFlyout

#pragma once

#include <windows.h>
#include <string>
#include "DateService.h"
#include "ThemeManager.h"

namespace CalendarFlyout {

enum class CalendarViewMode {
    Days,
    Months,
    Years
};

struct LayoutMetrics {
    int dpi{96};
    int width{340};
    int height{324};

    int paddingH{18};
    int paddingV{16};

    RECT headerRect{};
    RECT headerButtonRect{};
    RECT prevButtonRect{};
    RECT nextButtonRect{};

    RECT weekdaysRect{};
    RECT gridRect{};
    RECT selectorGridRect{};
    RECT bottomDateRect{};

    int cellWidth{0};      // base column width (for backward-compatible references)
    int cellHeight{0};
    int circleDiameter{0};
    int gridColX[8]{};     // pixel x boundaries for 7 columns (index 8 = right edge)

    int selectorCellWidth{0};
    int selectorCellHeight{0};
    int selectorColX[5]{}; // pixel x boundaries for 4 columns

    // Computed total content height (populated by CalculateLayout)
    int computedHeight{324};
};

class CalendarRenderer {
public:
    CalendarRenderer();
    ~CalendarRenderer();

    void UpdateDpi(int dpi, int windowWidth, int windowHeight);
    void Render(
        HDC hdc,
        const RECT& clientRect,
        const DateService& dateService,
        const ThemeColors& theme,
        int hoveredCellIndex = -1,
        bool hoveredPrev = false,
        bool hoveredNext = false,
        CalendarViewMode viewMode = CalendarViewMode::Days,
        int selectorYear = 2026,
        int yearPageStart = 2016,
        bool hoveredHeader = false,
        int hoveredSelectorIndex = -1,
        int pressedSelectorIndex = -1,
        int focusedSelectorIndex = -1
    );

    const LayoutMetrics& GetMetrics() const { return m_metrics; }
    int HitTestCell(POINT pt) const;
    int HitTestSelectorCell(POINT pt) const;
    bool HitTestHeader(POINT pt) const;
    bool HitTestPrev(POINT pt) const;
    bool HitTestNext(POINT pt) const;

private:
    void CalculateLayout(int width, int height);
    void EnsureFonts();
    void CleanupFonts();

    static void DrawFilledCircle(HDC hdc, int cx, int cy, int diameter, COLORREF color);
    static void DrawRoundedPill(HDC hdc, const RECT& rc, int radius, COLORREF fillColor);
    static void DrawChevron(HDC hdc, const RECT& rc, bool isLeft, COLORREF color, int dpi);

    LayoutMetrics m_metrics;

    HFONT m_hFontHeader{nullptr};
    HFONT m_hFontWeekday{nullptr};
    HFONT m_hFontDate{nullptr};
    HFONT m_hFontBottomDate{nullptr};
    int m_lastFontDpi{0};
};

} // namespace CalendarFlyout

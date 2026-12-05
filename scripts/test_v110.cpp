#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <iostream>
#include "../include/DateService.h"
#include "../include/CalendarRenderer.h"
#include "../include/CalendarWindow.h"
#include "../include/ThemeManager.h"

using namespace CalendarFlyout;

static void TestDateService() {
    std::cout << "[Test 1] DateService leap years, month lengths, Dec<->Jan..." << std::endl;
    assert(DateService::IsLeapYear(2024) == true);
    assert(DateService::IsLeapYear(2000) == true);
    assert(DateService::IsLeapYear(1900) == false);
    assert(DateService::IsLeapYear(2100) == false);

    assert(DateService::GetDaysInMonth(2024, 2) == 29);
    assert(DateService::GetDaysInMonth(2026, 2) == 28);
    assert(DateService::GetDaysInMonth(2026, 12) == 31);
    assert(DateService::GetDaysInMonth(2026, 4) == 30);

    DateService ds;
    ds.SetViewDate(2026, 12);
    assert(ds.GetViewYear() == 2026 && ds.GetViewMonth() == 12);
    ds.NavigateNextMonth();
    assert(ds.GetViewYear() == 2027 && ds.GetViewMonth() == 1);
    ds.NavigatePreviousMonth();
    assert(ds.GetViewYear() == 2026 && ds.GetViewMonth() == 12);

    ds.SetViewDate(2024, 2);
    auto grid = ds.GenerateCalendarGrid();
    assert(grid.size() == 42);
    int currentMonthDays = 0;
    for (const auto& d : grid) {
        if (d.isCurrentMonth) currentMonthDays++;
    }
    assert(currentMonthDays == 29);
    std::cout << "  -> Passed!" << std::endl;
}

static void TestAdaptivePositioning() {
    std::cout << "[Test 2] Adaptive Flyout Positioning (Bottom/Top/Left/Right + Clamping)..." << std::endl;
    const int winW = 340;
    const int winH = 324;
    const int dpi = 96;

    // 1. Bottom taskbar (1920x1080, taskbar height 48 -> work area bottom 1032)
    RECT workBottom{0, 0, 1920, 1032};
    RECT anchorBottom{1800, 1036, 1824, 1076};
    POINT pBottom = CalendarWindow::ComputeFlyoutPosition(workBottom, ABE_BOTTOM, &anchorBottom, winW, winH, dpi);
    assert(pBottom.x >= workBottom.left && pBottom.x + winW <= workBottom.right);
    assert(pBottom.y >= workBottom.top && pBottom.y + winH <= workBottom.bottom);
    assert(pBottom.y == workBottom.bottom - winH - 12);

    // 2. Top taskbar (taskbar height 48 -> work area top 48)
    RECT workTop{0, 48, 1920, 1080};
    RECT anchorTop{1800, 4, 1824, 44};
    POINT pTop = CalendarWindow::ComputeFlyoutPosition(workTop, ABE_TOP, &anchorTop, winW, winH, dpi);
    assert(pTop.x >= workTop.left && pTop.x + winW <= workTop.right);
    assert(pTop.y >= workTop.top && pTop.y + winH <= workTop.bottom);
    assert(pTop.y == workTop.top + 12); // Opens downward below top taskbar

    // 3. Left taskbar (taskbar width 64 -> work area left 64)
    RECT workLeft{64, 0, 1920, 1080};
    RECT anchorLeft{10, 900, 58, 924};
    POINT pLeft = CalendarWindow::ComputeFlyoutPosition(workLeft, ABE_LEFT, &anchorLeft, winW, winH, dpi);
    assert(pLeft.x == workLeft.left + 12);
    assert(pLeft.y >= workLeft.top && pLeft.y + winH <= workLeft.bottom);
    // Clamped upward only if anchorLeft.top + winH > workLeft.bottom
    assert(pLeft.y == workLeft.bottom - winH - 8);

    RECT anchorLeftHigh{10, 200, 58, 224};
    POINT pLeftHigh = CalendarWindow::ComputeFlyoutPosition(workLeft, ABE_LEFT, &anchorLeftHigh, winW, winH, dpi);
    assert(pLeftHigh.x == workLeft.left + 12);
    assert(pLeftHigh.y == anchorLeftHigh.top); // Downward-opening from anchor

    // 4. Right taskbar (taskbar width 64 -> work area right 1856)
    RECT workRight{0, 0, 1856, 1080};
    RECT anchorRight{1862, 200, 1910, 224};
    POINT pRight = CalendarWindow::ComputeFlyoutPosition(workRight, ABE_RIGHT, &anchorRight, winW, winH, dpi);
    assert(pRight.x == workRight.right - winW - 12);
    assert(pRight.y == anchorRight.top); // Downward-opening from anchor

    std::cout << "  -> Passed!" << std::endl;
}

static void TestRendererAndSelector() {
    std::cout << "[Test 3] CalendarRenderer Hit-Testing & Light/Dark Render (Days/Months/Years)..." << std::endl;
    CalendarRenderer renderer;
    renderer.UpdateDpi(96, 340, 0);
    const auto& m = renderer.GetMetrics();

    // Header button hit test
    POINT hdrPt{m.headerButtonRect.left + 10, (m.headerButtonRect.top + m.headerButtonRect.bottom) / 2};
    assert(renderer.HitTestHeader(hdrPt) == true);
    assert(renderer.HitTestPrev(hdrPt) == false);

    // Selector 4x3 grid hit test: check all 12 cells
    for (int i = 0; i < 12; ++i) {
        int col = i % 4;
        int row = i / 4;
        POINT cellPt{
            (m.selectorColX[col] + m.selectorColX[col + 1]) / 2,
            m.selectorGridRect.top + row * m.selectorCellHeight + m.selectorCellHeight / 2
        };
        assert(renderer.HitTestSelectorCell(cellPt) == i);
    }

    // Render all 3 modes in both Light and Dark themes into a memory DC
    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    HBITMAP hBmp = CreateCompatibleBitmap(hdcScreen, m.width, m.computedHeight);
    HGDIOBJ oldBmp = SelectObject(hdcMem, hBmp);
    RECT rc{0, 0, m.width, m.computedHeight};

    DateService ds;
    ThemeManager tm;
    for (bool dark : {true, false}) {
        tm.SetDarkModeOverride(dark);
        renderer.Render(hdcMem, rc, ds, tm.GetColors(), 5, true, false, CalendarViewMode::Days, 2026, 2016, true, -1, -1, -1);
        renderer.Render(hdcMem, rc, ds, tm.GetColors(), -1, false, true, CalendarViewMode::Months, 2026, 2016, true, 3, 4, 2);
        renderer.Render(hdcMem, rc, ds, tm.GetColors(), -1, false, false, CalendarViewMode::Years, 2026, 2016, false, 10, -1, 10);
    }

    SelectObject(hdcMem, oldBmp);
    DeleteObject(hBmp);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);
    std::cout << "  -> Passed!" << std::endl;
}

int main() {
    TestDateService();
    TestAdaptivePositioning();
    TestRendererAndSelector();
    std::cout << "=== ALL v1.1.0 UNIT TESTS PASSED ===" << std::endl;
    return 0;
}

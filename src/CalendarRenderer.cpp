#include "CalendarRenderer.h"
#include <vector>
#include <algorithm>

namespace CalendarFlyout {

namespace {
    inline int Scale(int val, int dpi) {
        return MulDiv(val, dpi, 96);
    }

    HFONT CreateDpiFont(const wchar_t* faceName, int ptSize, int weight, int dpi) {
        int height = -MulDiv(ptSize, dpi, 72);
        return CreateFontW(
            height,
            0,
            0,
            0,
            weight,
            FALSE,
            FALSE,
            FALSE,
            DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE,
            faceName
        );
    }
}

CalendarRenderer::CalendarRenderer() {
    CalculateLayout(m_metrics.width, m_metrics.height);
}

CalendarRenderer::~CalendarRenderer() {
    CleanupFonts();
}

void CalendarRenderer::CleanupFonts() {
    if (m_hFontHeader) { DeleteObject(m_hFontHeader); m_hFontHeader = nullptr; }
    if (m_hFontWeekday) { DeleteObject(m_hFontWeekday); m_hFontWeekday = nullptr; }
    if (m_hFontDate) { DeleteObject(m_hFontDate); m_hFontDate = nullptr; }
    if (m_hFontBottomDate) { DeleteObject(m_hFontBottomDate); m_hFontBottomDate = nullptr; }
    m_lastFontDpi = 0;
}

void CalendarRenderer::EnsureFonts() {
    if (m_lastFontDpi == m_metrics.dpi && m_hFontHeader != nullptr) {
        return;
    }
    CleanupFonts();

    // Prefer Segoe UI Variable Display for Windows 11; fallback to Segoe UI
    m_hFontHeader = CreateDpiFont(L"Segoe UI Variable Display", 15, FW_SEMIBOLD, m_metrics.dpi);
    m_hFontWeekday = CreateDpiFont(L"Segoe UI", 9, FW_NORMAL, m_metrics.dpi);
    m_hFontDate = CreateDpiFont(L"Segoe UI", 11, FW_NORMAL, m_metrics.dpi);
    m_hFontBottomDate = CreateDpiFont(L"Segoe UI Variable Display", 13, FW_SEMIBOLD, m_metrics.dpi);

    m_lastFontDpi = m_metrics.dpi;
}

void CalendarRenderer::UpdateDpi(int dpi, int windowWidth, int windowHeight) {
    m_metrics.dpi = dpi;
    CalculateLayout(windowWidth, windowHeight);
}

void CalendarRenderer::CalculateLayout(int width, int height) {
    m_metrics.width = width;
    m_metrics.height = height;

    int dpi = m_metrics.dpi;
    m_metrics.paddingH = Scale(18, dpi);
    m_metrics.paddingV = Scale(16, dpi);

    // 1. Header (Month/Year text on left, Chevrons on right)
    int headerHeight = Scale(32, dpi);
    m_metrics.headerRect = {
        m_metrics.paddingH,
        m_metrics.paddingV,
        width - m_metrics.paddingH,
        m_metrics.paddingV + headerHeight
    };

    int btnSize = Scale(28, dpi);
    int btnY = m_metrics.headerRect.top + (headerHeight - btnSize) / 2;

    m_metrics.nextButtonRect = {
        width - m_metrics.paddingH - btnSize,
        btnY,
        width - m_metrics.paddingH,
        btnY + btnSize
    };

    m_metrics.prevButtonRect = {
        m_metrics.nextButtonRect.left - btnSize - Scale(4, dpi),
        btnY,
        m_metrics.nextButtonRect.left - Scale(4, dpi),
        btnY + btnSize
    };

    m_metrics.headerButtonRect = {
        std::max(0, m_metrics.paddingH - Scale(6, dpi)),
        m_metrics.headerRect.top,
        m_metrics.prevButtonRect.left - Scale(8, dpi),
        m_metrics.headerRect.bottom
    };

    // 2. Weekdays
    int headerBottomSpacing = Scale(8, dpi);
    int weekdayHeight = Scale(24, dpi);
    int weekdaysTop = m_metrics.headerRect.bottom + headerBottomSpacing;

    m_metrics.weekdaysRect = {
        m_metrics.paddingH,
        weekdaysTop,
        width - m_metrics.paddingH,
        weekdaysTop + weekdayHeight
    };

    // 3. 42-cell Grid (7 columns x 6 rows)
    int gridTopSpacing = Scale(4, dpi);
    int gridTop = m_metrics.weekdaysRect.bottom + gridTopSpacing;
    int gridWidth = width - 2 * m_metrics.paddingH;

    m_metrics.cellWidth = gridWidth / 7;
    // Distribute leftover pixels across columns for pixel-perfect alignment.
    // This avoids a ragged right edge at some DPIs/window widths.
    int remainder = gridWidth - (m_metrics.cellWidth * 7);
    int x = m_metrics.paddingH;
    for (int col = 0; col < 7; ++col) {
        m_metrics.gridColX[col] = x;
        int colW = m_metrics.cellWidth + (col < remainder ? 1 : 0);
        x += colW;
    }
    m_metrics.gridColX[7] = x;

    // Base cell height
    m_metrics.cellHeight = Scale(32, dpi);
    int totalGridHeight = m_metrics.cellHeight * 6;

    m_metrics.gridRect = {
        m_metrics.paddingH,
        gridTop,
        m_metrics.gridColX[7],
        gridTop + totalGridHeight
    };

    // Circle diameter for hover / today selection
    m_metrics.circleDiameter = std::min(m_metrics.cellWidth - Scale(4, dpi), m_metrics.cellHeight - Scale(2, dpi));
    if (m_metrics.circleDiameter < Scale(24, dpi)) m_metrics.circleDiameter = Scale(24, dpi);

    // 4. Bottom Full-Date Display
    int bottomSpacing = Scale(8, dpi);   // comfortable spacing from grid to full date
    int bottomTop = m_metrics.gridRect.bottom + bottomSpacing;
    int bottomHeight = Scale(24, dpi);   // height for 13pt Segoe UI Variable

    m_metrics.bottomDateRect = {
        m_metrics.paddingH,
        bottomTop,
        width - m_metrics.paddingH,
        bottomTop + bottomHeight
    };

    // Balanced bottom padding: exactly equal to top padding (m_metrics.paddingV)
    m_metrics.computedHeight = bottomTop + bottomHeight + m_metrics.paddingV;
    m_metrics.height = m_metrics.computedHeight;

    // 5. Selector 4x3 Grid (Months / Years) occupying the area between header and bottom date
    int selTop = m_metrics.headerRect.bottom + Scale(10, dpi);
    int selBottom = m_metrics.bottomDateRect.top - Scale(10, dpi);
    int selWidth = width - 2 * m_metrics.paddingH;
    m_metrics.selectorCellWidth = selWidth / 4;
    int selRem = selWidth - (m_metrics.selectorCellWidth * 4);
    int sx = m_metrics.paddingH;
    for (int col = 0; col < 4; ++col) {
        m_metrics.selectorColX[col] = sx;
        sx += m_metrics.selectorCellWidth + (col < selRem ? 1 : 0);
    }
    m_metrics.selectorColX[4] = sx;
    m_metrics.selectorCellHeight = (selBottom - selTop) / 3;
    m_metrics.selectorGridRect = {
        m_metrics.paddingH,
        selTop,
        m_metrics.selectorColX[4],
        selTop + m_metrics.selectorCellHeight * 3
    };
}

int CalendarRenderer::HitTestCell(POINT pt) const {
    if (!PtInRect(&m_metrics.gridRect, pt)) {
        return -1;
    }

    int relY = pt.y - m_metrics.gridRect.top;
    int row = relY / m_metrics.cellHeight;

    // Use distributed column boundaries for accurate hit testing.
    int col = -1;
    for (int c = 0; c < 7; ++c) {
        if (pt.x >= m_metrics.gridColX[c] && pt.x < m_metrics.gridColX[c + 1]) {
            col = c;
            break;
        }
    }
    // Include exact right edge in the last column.
    if (col < 0 && pt.x == m_metrics.gridColX[7]) {
        col = 6;
    }

    if (col >= 0 && col < 7 && row >= 0 && row < 6) {
        int index = row * 7 + col;
        if (index >= 0 && index < 42) {
            return index;
        }
    }
    return -1;
}

bool CalendarRenderer::HitTestHeader(POINT pt) const {
    return PtInRect(&m_metrics.headerButtonRect, pt) != FALSE;
}

int CalendarRenderer::HitTestSelectorCell(POINT pt) const {
    if (!PtInRect(&m_metrics.selectorGridRect, pt)) {
        return -1;
    }
    int relY = pt.y - m_metrics.selectorGridRect.top;
    int row = relY / m_metrics.selectorCellHeight;
    int col = -1;
    for (int c = 0; c < 4; ++c) {
        if (pt.x >= m_metrics.selectorColX[c] && pt.x < m_metrics.selectorColX[c + 1]) {
            col = c;
            break;
        }
    }
    if (col < 0 && pt.x == m_metrics.selectorColX[4]) {
        col = 3;
    }
    if (col >= 0 && col < 4 && row >= 0 && row < 3) {
        return row * 4 + col;
    }
    return -1;
}

bool CalendarRenderer::HitTestPrev(POINT pt) const {
    return PtInRect(&m_metrics.prevButtonRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestNext(POINT pt) const {
    return PtInRect(&m_metrics.nextButtonRect, pt) != FALSE;
}

void CalendarRenderer::DrawFilledCircle(HDC hdc, int cx, int cy, int diameter, COLORREF color) {
    // GDI supersampling antialiasing:
    // Draw the circle at 3x size into an off-screen bitmap, then StretchBlt it back
    // down with HALFTONE mode. Windows blends neighboring pixels during downscale,
    // producing smooth edges — entirely pure GDI, no extra DLLs.
    const int SCALE = 3;
    int bigDiam = diameter * SCALE;

    HDC bigDC = CreateCompatibleDC(hdc);
    HBITMAP bigBmp = CreateCompatibleBitmap(hdc, bigDiam, bigDiam);
    HGDIOBJ oldBigBmp = SelectObject(bigDC, bigBmp);

    // Fill the oversized bitmap with the same background color we'll be blending into.
    // We use black here as a transparent sentinel; the final blit uses SRCCOPY after
    // compositing, so we fill with the destination area first by copying it in.
    // Simpler approach: use the window background color. Since we don't have it here,
    // we BitBlt the destination region into bigDC at 1:1 (stretched 3x) so the background
    // is correct before drawing the ellipse.
    // Actually — simpler and correct: fill bigDC with the destination pixels (StretchBlt from hdc).
    int r = diameter / 2;
    StretchBlt(bigDC, 0, 0, bigDiam, bigDiam, hdc, cx - r, cy - r, diameter, diameter, SRCCOPY);

    // Draw the circle at 3x size
    HBRUSH hBrush = CreateSolidBrush(color);
    HGDIOBJ oldBrush = SelectObject(bigDC, hBrush);
    HGDIOBJ oldPen = SelectObject(bigDC, GetStockObject(NULL_PEN));
    Ellipse(bigDC, 0, 0, bigDiam, bigDiam);
    SelectObject(bigDC, oldPen);
    SelectObject(bigDC, oldBrush);
    DeleteObject(hBrush);

    // Downscale back to destination with HALFTONE for smooth blending
    SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, nullptr);
    StretchBlt(hdc, cx - r, cy - r, diameter, diameter, bigDC, 0, 0, bigDiam, bigDiam, SRCCOPY);
    SetStretchBltMode(hdc, COLORONCOLOR); // restore default

    SelectObject(bigDC, oldBigBmp);
    DeleteObject(bigBmp);
    DeleteDC(bigDC);
}

void CalendarRenderer::DrawRoundedPill(HDC hdc, const RECT& rc, int radius, COLORREF fillColor) {
    const int SCALE = 3;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    int bigW = w * SCALE;
    int bigH = h * SCALE;

    HDC bigDC = CreateCompatibleDC(hdc);
    HBITMAP bigBmp = CreateCompatibleBitmap(hdc, bigW, bigH);
    HGDIOBJ oldBigBmp = SelectObject(bigDC, bigBmp);

    StretchBlt(bigDC, 0, 0, bigW, bigH, hdc, rc.left, rc.top, w, h, SRCCOPY);

    HBRUSH hBrush = CreateSolidBrush(fillColor);
    HGDIOBJ oldBrush = SelectObject(bigDC, hBrush);
    HGDIOBJ oldPen = SelectObject(bigDC, GetStockObject(NULL_PEN));
    int r2 = radius * 2 * SCALE;
    RoundRect(bigDC, 0, 0, bigW + 1, bigH + 1, r2, r2);
    SelectObject(bigDC, oldPen);
    SelectObject(bigDC, oldBrush);
    DeleteObject(hBrush);

    SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, nullptr);
    StretchBlt(hdc, rc.left, rc.top, w, h, bigDC, 0, 0, bigW, bigH, SRCCOPY);
    SetStretchBltMode(hdc, COLORONCOLOR);

    SelectObject(bigDC, oldBigBmp);
    DeleteObject(bigBmp);
    DeleteDC(bigDC);
}

void CalendarRenderer::DrawChevron(HDC hdc, const RECT& rc, bool isLeft, COLORREF color, int dpi) {
    // Supersampled GDI rendering for smooth chevron edges.
    // Draw as a filled polygon (solid triangle) instead of stroked lines:
    // this guarantees no gaps at the vertex join and no missing pixels
    // on diagonal segments after HALFTONE downsampling.
    const int SCALE = 3;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    const int bigW = w * SCALE;
    const int bigH = h * SCALE;

    HDC bigDC = CreateCompatibleDC(hdc);
    HBITMAP bigBmp = CreateCompatibleBitmap(hdc, bigW, bigH);
    HGDIOBJ oldBigBmp = SelectObject(bigDC, bigBmp);

    // Copy destination background so downscaling blends edges naturally.
    StretchBlt(bigDC, 0, 0, bigW, bigH, hdc, rc.left, rc.top, w, h, SRCCOPY);

    const int cx = bigW / 2;
    const int cy = bigH / 2;
    const int arm = Scale(4, dpi) * SCALE;
    const int span = Scale(5, dpi) * SCALE;

    HBRUSH hBrush = CreateSolidBrush(color);
    HGDIOBJ oldBrush = SelectObject(bigDC, hBrush);
    HGDIOBJ oldPen = SelectObject(bigDC, GetStockObject(NULL_PEN));

    POINT pts[3];
    if (isLeft) {
        // Points form a solid triangle pointing left: <
        pts[0] = {cx + arm, cy - span};  // top point
        pts[1] = {cx - arm, cy};          // vertex (leftmost)
        pts[2] = {cx + arm, cy + span};   // bottom point
    } else {
        // Points form a solid triangle pointing right: >
        pts[0] = {cx - arm, cy - span};   // top point
        pts[1] = {cx + arm, cy};          // vertex (rightmost)
        pts[2] = {cx - arm, cy + span};   // bottom point
    }

    Polygon(bigDC, pts, 3);

    SelectObject(bigDC, oldPen);
    SelectObject(bigDC, oldBrush);
    DeleteObject(hBrush);

    // Downscale back to destination with HALFTONE for smooth blending
    SetStretchBltMode(hdc, HALFTONE);
    SetBrushOrgEx(hdc, 0, 0, nullptr);
    StretchBlt(hdc, rc.left, rc.top, w, h, bigDC, 0, 0, bigW, bigH, SRCCOPY);
    SetStretchBltMode(hdc, COLORONCOLOR); // restore default

    SelectObject(bigDC, oldBigBmp);
    DeleteObject(bigBmp);
    DeleteDC(bigDC);
}

void CalendarRenderer::Render(
    HDC hdc,
    const RECT& clientRect,
    const DateService& dateService,
    const ThemeColors& theme,
    int hoveredCellIndex,
    bool hoveredPrev,
    bool hoveredNext,
    CalendarViewMode viewMode,
    int selectorYear,
    int yearPageStart,
    bool hoveredHeader,
    int hoveredSelectorIndex,
    int pressedSelectorIndex,
    int focusedSelectorIndex
) {
    EnsureFonts();

    int width = clientRect.right - clientRect.left;
    int height = clientRect.bottom - clientRect.top;

    // 1. Off-screen Double-Buffered Memory DC
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, width, height);
    HGDIOBJ oldBitmap = SelectObject(memDC, memBitmap);

    SetBkMode(memDC, TRANSPARENT);

    // 2. Window Background
    HBRUSH hBrBg = CreateSolidBrush(theme.background);
    FillRect(memDC, &clientRect, hBrBg);
    DeleteObject(hBrBg);

    // 3. No explicit border rectangle — DWM DWMWCP_ROUND handles window outline
    //    Drawing a Rectangle() here would paint sharp corners over DWM's rounded ones.

    // 4. Header text based on active view mode
    std::wstring headerText;
    if (viewMode == CalendarViewMode::Days) {
        headerText = dateService.GetFormattedViewHeader();
    } else if (viewMode == CalendarViewMode::Months) {
        headerText = std::to_wstring(selectorYear);
    } else {
        headerText = std::to_wstring(yearPageStart) + L" \u2013 " + std::to_wstring(yearPageStart + 11);
    }

    if (hoveredHeader && viewMode != CalendarViewMode::Years) {
        DrawRoundedPill(memDC, m_metrics.headerButtonRect, Scale(6, m_metrics.dpi), theme.chevronHoverBg);
    }

    SelectObject(memDC, m_hFontHeader);
    SetTextColor(memDC, theme.textNormal);

    RECT headerTextRect = m_metrics.headerRect;
    headerTextRect.right = m_metrics.prevButtonRect.left - Scale(8, m_metrics.dpi);
    DrawTextW(
        memDC,
        headerText.c_str(),
        -1,
        &headerTextRect,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
    );

    // 5. Navigation Chevrons
    // Previous Button
    if (hoveredPrev) {
        int cx = (m_metrics.prevButtonRect.left + m_metrics.prevButtonRect.right) / 2;
        int cy = (m_metrics.prevButtonRect.top + m_metrics.prevButtonRect.bottom) / 2;
        DrawFilledCircle(memDC, cx, cy, m_metrics.prevButtonRect.right - m_metrics.prevButtonRect.left, theme.chevronHoverBg);
    }
    DrawChevron(memDC, m_metrics.prevButtonRect, true, theme.chevronColor, m_metrics.dpi);

    // Next Button
    if (hoveredNext) {
        int cx = (m_metrics.nextButtonRect.left + m_metrics.nextButtonRect.right) / 2;
        int cy = (m_metrics.nextButtonRect.top + m_metrics.nextButtonRect.bottom) / 2;
        DrawFilledCircle(memDC, cx, cy, m_metrics.nextButtonRect.right - m_metrics.nextButtonRect.left, theme.chevronHoverBg);
    }
    DrawChevron(memDC, m_metrics.nextButtonRect, false, theme.chevronColor, m_metrics.dpi);

    if (viewMode == CalendarViewMode::Days) {
        // 6. Weekday Header (Su, Mo, Tu, We, Th, Fr, Sa)
        SelectObject(memDC, m_hFontWeekday);
        SetTextColor(memDC, theme.textWeekday);

        static const wchar_t* const weekdayLabels[7] = {
            L"Su", L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa"
        };

        for (int col = 0; col < 7; ++col) {
            RECT rcCol{
                m_metrics.gridColX[col],
                m_metrics.weekdaysRect.top,
                m_metrics.gridColX[col + 1],
                m_metrics.weekdaysRect.bottom
            };
            DrawTextW(
                memDC,
                weekdayLabels[col],
                -1,
                &rcCol,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
            );
        }

        // 7. 42-cell Monthly Grid
        std::vector<CalendarDay> grid = dateService.GenerateCalendarGrid();
        SelectObject(memDC, m_hFontDate);

        for (int i = 0; i < 42 && i < static_cast<int>(grid.size()); ++i) {
            const auto& cell = grid[i];
            int col = i % 7;
            int row = i / 7;

            RECT cellRect{
                m_metrics.gridColX[col],
                m_metrics.gridRect.top + row * m_metrics.cellHeight,
                m_metrics.gridColX[col + 1],
                m_metrics.gridRect.top + (row + 1) * m_metrics.cellHeight
            };

            int cx = (cellRect.left + cellRect.right) / 2;
            int cy = (cellRect.top + cellRect.bottom) / 2;
            bool isHovered = (i == hoveredCellIndex);

            COLORREF textColor = theme.textNormal;

            if (cell.isToday) {
                if (isHovered) {
                    DrawFilledCircle(memDC, cx, cy, m_metrics.circleDiameter + Scale(2, m_metrics.dpi), theme.normalHoverBg);
                }
                DrawFilledCircle(memDC, cx, cy, m_metrics.circleDiameter, theme.accentColor);
                textColor = theme.accentTextColor;
            } else if (cell.isSunday) {
                if (isHovered) {
                    DrawFilledCircle(memDC, cx, cy, m_metrics.circleDiameter, theme.sundayHoverBg);
                    textColor = theme.sundayHoverText;
                } else {
                    textColor = cell.isCurrentMonth ? theme.sundayRed : theme.textMuted;
                }
            } else {
                if (isHovered) {
                    DrawFilledCircle(memDC, cx, cy, m_metrics.circleDiameter, theme.normalHoverBg);
                    textColor = theme.textNormal;
                } else {
                    textColor = cell.isCurrentMonth ? theme.textNormal : theme.textMuted;
                }
            }

            std::wstring dayStr = std::to_wstring(cell.day);
            SetTextColor(memDC, textColor);
            DrawTextW(
                memDC,
                dayStr.c_str(),
                -1,
                &cellRect,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
            );
        }
    } else {
        // 6b / 7b. 4x3 Selector Grid (Months or Years)
        static const wchar_t* const monthShort[12] = {
            L"Jan", L"Feb", L"Mar", L"Apr",
            L"May", L"Jun", L"Jul", L"Aug",
            L"Sep", L"Oct", L"Nov", L"Dec"
        };

        SelectObject(memDC, m_hFontDate);
        const int insetX = Scale(4, m_metrics.dpi);
        const int insetY = Scale(8, m_metrics.dpi);
        const int pillRadius = Scale(6, m_metrics.dpi);

        for (int i = 0; i < 12; ++i) {
            int col = i % 4;
            int row = i / 4;

            RECT cellRect{
                m_metrics.selectorColX[col] + insetX,
                m_metrics.selectorGridRect.top + row * m_metrics.selectorCellHeight + insetY,
                m_metrics.selectorColX[col + 1] - insetX,
                m_metrics.selectorGridRect.top + (row + 1) * m_metrics.selectorCellHeight - insetY
            };

            bool isSelected = false;
            bool isCurrentReal = false;
            std::wstring label;

            if (viewMode == CalendarViewMode::Months) {
                int m = i + 1;
                label = monthShort[i];
                isSelected = (selectorYear == dateService.GetViewYear() && m == dateService.GetViewMonth());
                isCurrentReal = (selectorYear == dateService.GetCurrentYear() && m == dateService.GetCurrentMonth());
            } else {
                int y = yearPageStart + i;
                label = std::to_wstring(y);
                isSelected = (y == selectorYear);
                isCurrentReal = (y == dateService.GetCurrentYear());
            }

            bool isPressed = (i == pressedSelectorIndex);
            bool isHovered = (i == hoveredSelectorIndex);
            bool isFocused = (i == focusedSelectorIndex);

            COLORREF textColor = theme.textNormal;
            if (isSelected) {
                DrawRoundedPill(memDC, cellRect, pillRadius, theme.accentColor);
                textColor = theme.accentTextColor;
            } else if (isPressed) {
                DrawRoundedPill(memDC, cellRect, pillRadius, theme.chevronHoverBg);
            } else if (isHovered || isFocused) {
                DrawRoundedPill(memDC, cellRect, pillRadius, theme.normalHoverBg);
            }

            if (!isSelected && isCurrentReal) {
                textColor = theme.accentColor;
            }

            SetTextColor(memDC, textColor);
            DrawTextW(
                memDC,
                label.c_str(),
                -1,
                &cellRect,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
            );
        }
    }

    // 8. Bottom Full-Date Display (ALWAYS today's real date)
    SelectObject(memDC, m_hFontBottomDate);
    SetTextColor(memDC, theme.textNormal);

    std::wstring fullDateStr = dateService.GetFormattedFullDate();
    DrawTextW(
        memDC,
        fullDateStr.c_str(),
        -1,
        &m_metrics.bottomDateRect,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX
    );

    // 9. Blit Double-Buffered Image to Screen
    BitBlt(hdc, clientRect.left, clientRect.top, width, height, memDC, 0, 0, SRCCOPY);

    // 10. Clean up Memory DC and Bitmap
    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);
}

} // namespace CalendarFlyout

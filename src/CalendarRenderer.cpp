#include "CalendarRenderer.h"
#include "Localization.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace CalendarFlyout {

namespace {
    inline int Scale(int val, int dpi) {
        return MulDiv(val, dpi, 96);
    }

    inline float ScaleF(float val, int dpi) {
        return val * static_cast<float>(dpi) / 96.0f;
    }

    template <typename T>
    void SafeRelease(T*& ptr) {
        if (ptr) {
            ptr->Release();
            ptr = nullptr;
        }
    }

    std::wstring FormatDayRanges(const std::vector<int>& days, const wchar_t* monthShort) {
        if (days.empty()) return L"";
        std::wstring out;
        size_t i = 0;
        while (i < days.size()) {
            size_t j = i;
            while (j + 1 < days.size() && days[j + 1] == days[j] + 1) {
                ++j;
            }
            if (!out.empty()) out += L", ";
            if (j == i) {
                out += std::to_wstring(days[i]);
            } else {
                out += std::to_wstring(days[i]) + L"\u2013" + std::to_wstring(days[j]);
            }
            i = j + 1;
        }
        out += L" ";
        out += monthShort;
        return out;
    }
}

CalendarRenderer::CalendarRenderer() {
    CalculateLayout(m_metrics.width, m_metrics.height, 0);
}

CalendarRenderer::~CalendarRenderer() {
    ReleaseBuffers();
    ReleaseTextFormats();
}

void CalendarRenderer::ReleaseBuffers() {
    m_canvas.Release();
    m_text.ReleaseSurface();
}

void CalendarRenderer::ReleaseTextFormats() {
    SafeRelease(m_fmtHeader);
    SafeRelease(m_fmtWeekday);
    SafeRelease(m_fmtDate);
    SafeRelease(m_fmtDateBold);
    SafeRelease(m_fmtFooter);
    SafeRelease(m_fmtSmall);
    SafeRelease(m_fmtSmallBold);
    SafeRelease(m_fmtSmallCenter);
    SafeRelease(m_fmtSmallCenterBold);
    SafeRelease(m_fmtHolidayName);
    m_lastFormatDpi = 0;
}

bool CalendarRenderer::EnsureTextFormats() {
    if (!m_text.Init()) return false;
    if (m_lastFormatDpi == m_metrics.dpi && m_fmtHeader != nullptr) return true;

    ReleaseTextFormats();

    const wchar_t* displayFont = m_text.HasFamily(L"Segoe UI Variable Display")
        ? L"Segoe UI Variable Display" : L"Segoe UI";
    const wchar_t* textFont = m_text.HasFamily(L"Segoe UI Variable Text")
        ? L"Segoe UI Variable Text" : L"Segoe UI";

    const int dpi = m_metrics.dpi;
    m_fmtHeader = m_text.CreateFormat(displayFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, ScaleF(15.0f, dpi),
                                      DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtWeekday = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_MEDIUM, ScaleF(11.5f, dpi),
                                       DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtDate = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_NORMAL, ScaleF(13.0f, dpi),
                                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtDateBold = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, ScaleF(13.0f, dpi),
                                        DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtFooter = m_text.CreateFormat(displayFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, ScaleF(12.5f, dpi),
                                      DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    m_fmtSmall = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_NORMAL, ScaleF(12.0f, dpi),
                                     DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    m_fmtSmallBold = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, ScaleF(11.5f, dpi),
                                         DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtSmallCenter = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_NORMAL, ScaleF(12.0f, dpi),
                                           DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtSmallCenterBold = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_SEMI_BOLD, ScaleF(11.5f, dpi),
                                               DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_fmtHolidayName = m_text.CreateFormat(textFont, DWRITE_FONT_WEIGHT_NORMAL, ScaleF(11.5f, dpi),
                                           DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    m_lastFormatDpi = dpi;
    return m_fmtHeader != nullptr;
}

std::vector<GroupedHoliday> CalendarRenderer::GroupMonthHolidays(
    const HolidayService& holidayService,
    int year,
    int month,
    bool indonesian
) {
    std::vector<Holiday> raw = holidayService.GetMonth(year, month);
    std::vector<GroupedHoliday> grouped;
    if (raw.empty()) return grouped;

    // Group entries sharing the same (kind, name) so multi-day holidays like Idulfitri
    // collapse into one clean line (e.g. "21–22 Mar · Hari Raya Idulfitri 1447 H").
    struct Bucket {
        HolidayKind kind;
        std::wstring name;
        std::vector<int> days;
        int firstDay;
    };
    std::vector<Bucket> buckets;

    for (const auto& h : raw) {
        const std::wstring& name = indonesian ? h.nameId : h.nameEn;
        bool merged = false;
        for (auto& b : buckets) {
            if (b.kind == h.kind && b.name == name) {
                if (std::find(b.days.begin(), b.days.end(), h.day) == b.days.end()) {
                    b.days.push_back(h.day);
                }
                merged = true;
                break;
            }
        }
        if (!merged) {
            buckets.push_back(Bucket{h.kind, name, {h.day}, h.day});
        }
    }

    const wchar_t* mShort = L10n::MonthShort(indonesian, month);
    for (auto& b : buckets) {
        std::sort(b.days.begin(), b.days.end());
        grouped.push_back(GroupedHoliday{FormatDayRanges(b.days, mShort), b.name, b.kind});
        if (grouped.size() >= 5) break; // keep flyout compact
    }
    return grouped;
}

void CalendarRenderer::UpdateDpi(int dpi, int windowWidth, int windowHeight, int holidayRowCount) {
    m_metrics.dpi = (dpi > 0) ? dpi : 96;
    CalculateLayout(windowWidth, windowHeight, holidayRowCount);
}

void CalendarRenderer::CalculateLayout(int width, int height, int holidayRowCount) {
    m_metrics.width = width;
    m_metrics.height = height;
    m_metrics.holidayRowCount = std::clamp(holidayRowCount, 0, 5);

    const int dpi = m_metrics.dpi;
    m_metrics.paddingH = Scale(18, dpi);
    m_metrics.paddingV = Scale(15, dpi);

    // 1. Header
    const int headerHeight = Scale(32, dpi);
    m_metrics.headerRect = {
        m_metrics.paddingH,
        m_metrics.paddingV,
        width - m_metrics.paddingH,
        m_metrics.paddingV + headerHeight
    };

    const int btnSize = Scale(30, dpi);
    const int btnY = m_metrics.headerRect.top + (headerHeight - btnSize) / 2;

    // Rightmost: Down arrow (Next), left of it: Up arrow (Prev)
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
        std::max(0, m_metrics.paddingH - Scale(8, dpi)),
        m_metrics.headerRect.top,
        m_metrics.prevButtonRect.left - Scale(8, dpi),
        m_metrics.headerRect.bottom
    };

    // 2. Weekdays
    const int weekdaysTop = m_metrics.headerRect.bottom + Scale(8, dpi);
    const int weekdayHeight = Scale(22, dpi);
    m_metrics.weekdaysRect = {
        m_metrics.paddingH,
        weekdaysTop,
        width - m_metrics.paddingH,
        weekdaysTop + weekdayHeight
    };

    // 3. 42-cell Grid (7x6)
    const int gridTop = m_metrics.weekdaysRect.bottom + Scale(3, dpi);
    const int gridWidth = width - 2 * m_metrics.paddingH;

    m_metrics.cellWidth = gridWidth / 7;
    const int remainder = gridWidth - (m_metrics.cellWidth * 7);
    int x = m_metrics.paddingH;
    for (int col = 0; col < 7; ++col) {
        m_metrics.gridColX[col] = x;
        x += m_metrics.cellWidth + (col < remainder ? 1 : 0);
    }
    m_metrics.gridColX[7] = x;

    m_metrics.cellHeight = Scale(36, dpi); // extra room for holiday dot below number
    const int totalGridHeight = m_metrics.cellHeight * 6;
    m_metrics.gridRect = {
        m_metrics.paddingH,
        gridTop,
        m_metrics.gridColX[7],
        gridTop + totalGridHeight
    };

    m_metrics.circleDiameter = std::min(m_metrics.cellWidth - Scale(5, dpi), m_metrics.cellHeight - Scale(4, dpi));
    if (m_metrics.circleDiameter < Scale(26, dpi)) m_metrics.circleDiameter = Scale(26, dpi);

    // 4. Optional Indonesian holiday legend below the grid
    int afterContentBottom = m_metrics.gridRect.bottom;
    m_metrics.holidayRowHeight = Scale(20, dpi);
    if (m_metrics.holidayRowCount > 0) {
        const int hDivTop = afterContentBottom + Scale(8, dpi);
        m_metrics.holidayDividerRect = {
            m_metrics.paddingH,
            hDivTop,
            width - m_metrics.paddingH,
            hDivTop + std::max(1, Scale(1, dpi))
        };
        const int listTop = m_metrics.holidayDividerRect.bottom + Scale(7, dpi);
        const int listH = m_metrics.holidayRowCount * m_metrics.holidayRowHeight;
        m_metrics.holidayListRect = {
            m_metrics.paddingH,
            listTop,
            width - m_metrics.paddingH,
            listTop + listH
        };
        afterContentBottom = m_metrics.holidayListRect.bottom;
    } else {
        m_metrics.holidayDividerRect = {0, 0, 0, 0};
        m_metrics.holidayListRect = {0, 0, 0, 0};
    }

    // 5. Hairline divider above footer
    const int dividerTop = afterContentBottom + Scale(9, dpi);
    m_metrics.dividerRect = {
        m_metrics.paddingH,
        dividerTop,
        width - m_metrics.paddingH,
        dividerTop + std::max(1, Scale(1, dpi))
    };

    // 6. Footer: Today date (left) + optional Today pill + Settings gear button (right corner)
    const int bottomTop = m_metrics.dividerRect.bottom + Scale(7, dpi);
    const int bottomHeight = Scale(30, dpi);
    const int gearSize = Scale(28, dpi);
    const int gearY = bottomTop + (bottomHeight - gearSize) / 2;

    m_metrics.settingsButtonRect = {
        width - m_metrics.paddingH - gearSize,
        gearY,
        width - m_metrics.paddingH,
        gearY + gearSize
    };

    const int todayPillW = Scale(60, dpi);
    const int todayPillH = Scale(24, dpi);
    const int todayPillY = bottomTop + (bottomHeight - todayPillH) / 2;
    m_metrics.todayPillRect = {
        m_metrics.settingsButtonRect.left - Scale(6, dpi) - todayPillW,
        todayPillY,
        m_metrics.settingsButtonRect.left - Scale(6, dpi),
        todayPillY + todayPillH
    };

    m_metrics.bottomDateRect = {
        m_metrics.paddingH,
        bottomTop,
        m_metrics.todayPillRect.left - Scale(6, dpi),
        bottomTop + bottomHeight
    };

    m_metrics.footerButtonRect = {
        std::max(0, m_metrics.paddingH - Scale(8, dpi)),
        bottomTop,
        m_metrics.todayPillRect.left - Scale(4, dpi),
        bottomTop + bottomHeight
    };

    m_metrics.computedHeight = bottomTop + bottomHeight + Scale(13, dpi);
    m_metrics.height = m_metrics.computedHeight;

    // 7. 4x3 Selector Grid (Months / Years)
    const int selTop = m_metrics.headerRect.bottom + Scale(14, dpi);
    const int selBottom = m_metrics.dividerRect.top - Scale(12, dpi);
    const int selWidth = width - 2 * m_metrics.paddingH;
    m_metrics.selectorCellWidth = selWidth / 4;
    const int selRem = selWidth - (m_metrics.selectorCellWidth * 4);
    int sx = m_metrics.paddingH;
    for (int col = 0; col < 4; ++col) {
        m_metrics.selectorColX[col] = sx;
        sx += m_metrics.selectorCellWidth + (col < selRem ? 1 : 0);
    }
    m_metrics.selectorColX[4] = sx;
    m_metrics.selectorCellHeight = std::max(Scale(44, dpi), (selBottom - selTop) / 3);
    m_metrics.selectorGridRect = {
        m_metrics.paddingH,
        selTop,
        m_metrics.selectorColX[4],
        selTop + m_metrics.selectorCellHeight * 3
    };

    // 8. In-Flyout Settings Panel geometry (clean, spacious — no Glass Style submenu)
    const int sLeft = m_metrics.paddingH;
    const int sRight = width - m_metrics.paddingH;
    const int sWidth = sRight - sLeft;
    int sy = m_metrics.headerRect.bottom + Scale(18, dpi);

    // Language segmented control
    sy += Scale(20, dpi);
    const int segH = Scale(34, dpi);
    const int segPad = Scale(3, dpi);
    const int segW2 = (sWidth - segPad * 2) / 2;
    for (int i = 0; i < 2; ++i) {
        m_metrics.settingsLangRects[i] = {
            sLeft + segPad + i * segW2,
            sy + segPad,
            (i == 1) ? (sRight - segPad) : (sLeft + segPad + (i + 1) * segW2),
            sy + segH - segPad
        };
    }
    sy += segH + Scale(16, dpi);

    // Toggle rows
    const int rowH = Scale(42, dpi);
    m_metrics.settingsHoverRect = { sLeft, sy, sRight, sy + rowH };
    sy += rowH + Scale(8, dpi);
    m_metrics.settingsStartupRect = { sLeft, sy, sRight, sy + rowH };
    sy += rowH + Scale(16, dpi);

    // Exit button
    const int exitH = Scale(36, dpi);
    m_metrics.settingsExitRect = { sLeft, sy, sRight, sy + exitH };
}

int CalendarRenderer::HitTestCell(POINT pt) const {
    if (!PtInRect(&m_metrics.gridRect, pt)) return -1;
    int row = (pt.y - m_metrics.gridRect.top) / m_metrics.cellHeight;
    int col = -1;
    for (int c = 0; c < 7; ++c) {
        if (pt.x >= m_metrics.gridColX[c] && pt.x < m_metrics.gridColX[c + 1]) {
            col = c;
            break;
        }
    }
    if (col < 0 && pt.x == m_metrics.gridColX[7]) col = 6;
    if (col >= 0 && col < 7 && row >= 0 && row < 6) {
        return row * 7 + col;
    }
    return -1;
}

int CalendarRenderer::HitTestSelectorCell(POINT pt) const {
    if (!PtInRect(&m_metrics.selectorGridRect, pt)) return -1;
    int row = (pt.y - m_metrics.selectorGridRect.top) / m_metrics.selectorCellHeight;
    int col = -1;
    for (int c = 0; c < 4; ++c) {
        if (pt.x >= m_metrics.selectorColX[c] && pt.x < m_metrics.selectorColX[c + 1]) {
            col = c;
            break;
        }
    }
    if (col < 0 && pt.x == m_metrics.selectorColX[4]) col = 3;
    if (col >= 0 && col < 4 && row >= 0 && row < 3) {
        return row * 4 + col;
    }
    return -1;
}

bool CalendarRenderer::HitTestHeader(POINT pt) const {
    return PtInRect(&m_metrics.headerButtonRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestPrev(POINT pt) const {
    return PtInRect(&m_metrics.prevButtonRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestNext(POINT pt) const {
    return PtInRect(&m_metrics.nextButtonRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestFooter(POINT pt) const {
    return PtInRect(&m_metrics.footerButtonRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestTodayPill(POINT pt) const {
    return PtInRect(&m_metrics.todayPillRect, pt) != FALSE;
}

bool CalendarRenderer::HitTestSettingsButton(POINT pt) const {
    return PtInRect(&m_metrics.settingsButtonRect, pt) != FALSE;
}

SettingsHit CalendarRenderer::HitTestSettingsItem(POINT pt) const {
    if (PtInRect(&m_metrics.settingsLangRects[0], pt)) return SettingsHit::LangId;
    if (PtInRect(&m_metrics.settingsLangRects[1], pt)) return SettingsHit::LangEn;
    if (PtInRect(&m_metrics.settingsHoverRect, pt)) return SettingsHit::ToggleHover;
    if (PtInRect(&m_metrics.settingsStartupRect, pt)) return SettingsHit::ToggleStartup;
    if (PtInRect(&m_metrics.settingsExitRect, pt)) return SettingsHit::ExitApp;
    return SettingsHit::None;
}

void CalendarRenderer::DrawUpDownChevron(const RECT& rc, bool isUp, const RgbaColor& color, float alpha, float strokeW) {
    const float cx = (rc.left + rc.right) * 0.5f;
    const float cy = (rc.top + rc.bottom) * 0.5f;
    const float hw = ScaleF(4.6f, m_metrics.dpi);
    const float hh = ScaleF(2.5f, m_metrics.dpi);

    if (isUp) {
        m_canvas.DrawSegment(cx - hw, cy + hh, cx, cy - hh, strokeW, color, alpha);
        m_canvas.DrawSegment(cx, cy - hh, cx + hw, cy + hh, strokeW, color, alpha);
    } else {
        m_canvas.DrawSegment(cx - hw, cy - hh, cx, cy + hh, strokeW, color, alpha);
        m_canvas.DrawSegment(cx, cy + hh, cx + hw, cy - hh, strokeW, color, alpha);
    }
}

void CalendarRenderer::DrawHeaderCaret(float cx, float cy, bool pointUp, const RgbaColor& color, float alpha, float scale) {
    const float hw = 3.3f * scale;
    const float hh = 1.9f * scale;
    const float stroke = 1.4f * scale;
    if (pointUp) {
        m_canvas.DrawSegment(cx - hw, cy + hh, cx, cy - hh, stroke, color, alpha);
        m_canvas.DrawSegment(cx, cy - hh, cx + hw, cy + hh, stroke, color, alpha);
    } else {
        m_canvas.DrawSegment(cx - hw, cy - hh, cx, cy + hh, stroke, color, alpha);
        m_canvas.DrawSegment(cx, cy + hh, cx + hw, cy - hh, stroke, color, alpha);
    }
}

void CalendarRenderer::DrawBackArrow(float cx, float cy, const RgbaColor& color, float alpha, float scale) {
    const float stroke = 1.55f * scale;
    const float hw = 4.5f * scale;
    const float hh = 3.8f * scale;
    m_canvas.DrawSegment(cx + hw, cy, cx - hw, cy, stroke, color, alpha);
    m_canvas.DrawSegment(cx - hw, cy, cx - hw + hh, cy - hh, stroke, color, alpha);
    m_canvas.DrawSegment(cx - hw, cy, cx - hw + hh, cy + hh, stroke, color, alpha);
}

void CalendarRenderer::DrawGearIcon(const RECT& rc, const RgbaColor& color, float alpha, float scale) {
    const float cx = (rc.left + rc.right) * 0.5f;
    const float cy = (rc.top + rc.bottom) * 0.5f;
    const float outerR = 5.4f * scale;
    const float innerR = 2.3f * scale;
    const float ringW = 1.45f * scale;

    // Center ring & outer body ring
    m_canvas.StrokeCircle(cx, cy, innerR, ringW, color, alpha);
    m_canvas.StrokeCircle(cx, cy, outerR, ringW, color, alpha);

    // 8 crisp analytic teeth around the perimeter
    constexpr float kPi = 3.14159265f;
    const float r0 = outerR + 0.4f * scale;
    const float r1 = outerR + 2.1f * scale;
    const float toothW = 1.75f * scale;
    for (int i = 0; i < 8; ++i) {
        const float ang = static_cast<float>(i) * (kPi * 0.25f);
        const float ca = std::cos(ang);
        const float sa = std::sin(ang);
        m_canvas.DrawSegment(cx + ca * r0, cy + sa * r0, cx + ca * r1, cy + sa * r1, toothW, color, alpha);
    }
}

void CalendarRenderer::DrawToggleSwitch(float rightX, float cy, bool on, const ThemeColors& theme, float alpha, float scale) {
    const float w = 34.0f * scale;
    const float h = 18.0f * scale;
    const float l = rightX - w;
    const float t = cy - h * 0.5f;
    const float r = rightX;
    const float b = cy + h * 0.5f;
    const float rad = h * 0.5f;

    if (on) {
        m_canvas.FillRoundRect(l, t, r, b, rad, theme.accentFill, alpha);
        const float knobR = 5.8f * scale;
        m_canvas.FillCircle(r - rad, cy, knobR, theme.accentText, alpha);
    } else {
        m_canvas.FillRoundRect(l, t, r, b, rad, theme.segmentTrack, alpha);
        m_canvas.StrokeRoundRect(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f, rad, 1.15f * scale, theme.textSecondary, alpha * 0.7f);
        const float knobR = 5.2f * scale;
        m_canvas.FillCircle(l + rad, cy, knobR, theme.textSecondary, alpha);
    }
}

void CalendarRenderer::Render(
    HDC hdc,
    const RECT& clientRect,
    const DateService& dateService,
    const HolidayService& holidayService,
    const ThemeColors& theme,
    const RenderState& state
) {
    const int width = clientRect.right - clientRect.left;
    const int height = clientRect.bottom - clientRect.top;
    if (width <= 0 || height <= 0) return;

    if (!EnsureTextFormats()) return;
    if (!m_canvas.Resize(width, height)) return;
    if (!m_text.EnsureSurface(width, height)) return;

    const float dpiScale = static_cast<float>(m_metrics.dpi) / 96.0f;
    const float wAlpha = std::clamp(state.windowOpacity, 0.0f, 1.0f);
    const float cAlpha = std::clamp(state.contentOpacity, 0.0f, 1.0f) * wAlpha;
    const float hAlpha = std::clamp(state.hoverAnimAlpha, 0.0f, 1.0f);

    // 1. Liquid Glass base fill (low premultiplied alpha lets real-time desktop blur shine clearly!)
    if (state.hasBackdropBlur) {
        RgbaColor tint = theme.glassTint;
        tint.a *= wAlpha;
        m_canvas.Clear(tint);
        // Subtle macOS Liquid Glass diagonal top specular sheen
        m_canvas.FillLiquidSheen(static_cast<float>(width), static_cast<float>(height), theme.liquidSheen, wAlpha);
    } else {
        RgbaColor solid = theme.fallbackSolidBg;
        solid.a *= wAlpha;
        m_canvas.Clear(solid);
    }

    // 2. Subtle Fluent Reveal cursor spotlight
    if (state.pointerInside && wAlpha > 0.2f) {
        m_canvas.FillGlow(
            static_cast<float>(state.cursorPos.x),
            static_cast<float>(state.cursorPos.y),
            195.0f * dpiScale,
            theme.spotlight,
            wAlpha
        );
    }

    // 3. Double-bevel Liquid Glass Refractive Rim hugging Windows 11 rounded corners
    {
        const float inset = 0.75f * dpiScale;
        const float cornerR = 8.0f * dpiScale;
        m_canvas.StrokeRoundRectGradient(
            inset, inset,
            static_cast<float>(width) - inset,
            static_cast<float>(height) - inset,
            cornerR, 1.25f * dpiScale,
            theme.rimTop, theme.rimBottom, wAlpha
        );
        const float innerInset = 1.9f * dpiScale;
        m_canvas.StrokeRoundRect(
            innerInset, innerInset,
            static_cast<float>(width) - innerInset,
            static_cast<float>(height) - innerInset,
            std::max(1.0f, cornerR - 1.0f * dpiScale), 0.9f * dpiScale,
            theme.rimInner, wAlpha
        );
    }

    // 4. Header
    if (state.viewMode == CalendarViewMode::Settings) {
        if (state.hoveredHeader) {
            m_canvas.FillRoundRect(
                static_cast<float>(m_metrics.headerButtonRect.left),
                static_cast<float>(m_metrics.headerButtonRect.top),
                static_cast<float>(m_metrics.headerButtonRect.right),
                static_cast<float>(m_metrics.headerButtonRect.bottom),
                8.0f * dpiScale, theme.hoverFill, wAlpha * hAlpha
            );
        }
        const float arrowCx = static_cast<float>(m_metrics.headerRect.left) + 7.0f * dpiScale;
        const float arrowCy = (m_metrics.headerRect.top + m_metrics.headerRect.bottom) * 0.5f;
        DrawBackArrow(arrowCx, arrowCy, theme.textPrimary, wAlpha, dpiScale);

        const wchar_t* title = L10n::Text(state.isIndonesian, L10n::TextId::Settings);
        m_text.Draw(
            m_canvas, title, static_cast<UINT32>(wcslen(title)), m_fmtHeader,
            arrowCx + 14.0f * dpiScale,
            static_cast<float>(m_metrics.headerRect.top),
            static_cast<float>(m_metrics.headerRect.right),
            static_cast<float>(m_metrics.headerRect.bottom),
            theme.textPrimary, wAlpha
        );
    } else {
        std::wstring headerText;
        if (state.viewMode == CalendarViewMode::Days) {
            headerText = dateService.GetFormattedViewHeader();
        } else if (state.viewMode == CalendarViewMode::Months) {
            headerText = std::to_wstring(state.selectorYear);
        } else {
            headerText = std::to_wstring(state.yearPageStart) + L" \u2013 " + std::to_wstring(state.yearPageStart + 11);
        }

        if (state.hoveredHeader && state.viewMode != CalendarViewMode::Years) {
            m_canvas.FillRoundRect(
                static_cast<float>(m_metrics.headerButtonRect.left),
                static_cast<float>(m_metrics.headerButtonRect.top),
                static_cast<float>(m_metrics.headerButtonRect.right),
                static_cast<float>(m_metrics.headerButtonRect.bottom),
                8.0f * dpiScale, theme.hoverFill, wAlpha * hAlpha
            );
        }

        const float hLeft = static_cast<float>(m_metrics.headerRect.left);
        const float hTop = static_cast<float>(m_metrics.headerRect.top);
        const float hRight = static_cast<float>(m_metrics.prevButtonRect.left - Scale(14, m_metrics.dpi));
        const float hBottom = static_cast<float>(m_metrics.headerRect.bottom);
        m_text.Draw(
            m_canvas, headerText.c_str(), static_cast<UINT32>(headerText.length()),
            m_fmtHeader, hLeft, hTop, hRight, hBottom, theme.textPrimary, wAlpha
        );

        if (state.viewMode != CalendarViewMode::Years) {
            const float tw = m_text.MeasureWidth(headerText.c_str(), static_cast<UINT32>(headerText.length()), m_fmtHeader);
            const float caretX = hLeft + tw + 9.0f * dpiScale;
            const float caretY = (hTop + hBottom) * 0.5f + 1.0f * dpiScale;
            if (caretX + 7.0f * dpiScale < static_cast<float>(m_metrics.prevButtonRect.left)) {
                DrawHeaderCaret(caretX, caretY, state.viewMode == CalendarViewMode::Months,
                                theme.textSecondary, wAlpha, dpiScale);
            }
        }

        // Up (Previous) and Down (Next) navigation arrows
        const float btnR = 8.0f * dpiScale;
        if (state.hoveredPrev) {
            m_canvas.FillRoundRect(
                static_cast<float>(m_metrics.prevButtonRect.left),
                static_cast<float>(m_metrics.prevButtonRect.top),
                static_cast<float>(m_metrics.prevButtonRect.right),
                static_cast<float>(m_metrics.prevButtonRect.bottom),
                btnR, theme.hoverFill, wAlpha * hAlpha
            );
        }
        DrawUpDownChevron(m_metrics.prevButtonRect, true, theme.chevron, wAlpha, 1.55f * dpiScale);

        if (state.hoveredNext) {
            m_canvas.FillRoundRect(
                static_cast<float>(m_metrics.nextButtonRect.left),
                static_cast<float>(m_metrics.nextButtonRect.top),
                static_cast<float>(m_metrics.nextButtonRect.right),
                static_cast<float>(m_metrics.nextButtonRect.bottom),
                btnR, theme.hoverFill, wAlpha * hAlpha
            );
        }
        DrawUpDownChevron(m_metrics.nextButtonRect, false, theme.chevron, wAlpha, 1.55f * dpiScale);
    }

    // 5. Main Content Area (clipped for smooth slide transitions)
    const float clipTop = static_cast<float>(m_metrics.headerRect.bottom + Scale(2, m_metrics.dpi));
    const float clipBottom = static_cast<float>(m_metrics.dividerRect.top - Scale(2, m_metrics.dpi));
    m_canvas.SetClip(0.0f, clipTop, static_cast<float>(width), clipBottom);
    const float oy = state.contentOffsetY;

    if (state.viewMode == CalendarViewMode::Days) {
        // Weekdays
        for (int col = 0; col < 7; ++col) {
            const wchar_t* wLabel = L10n::WeekdayShort(state.isIndonesian, col);
            const RgbaColor& wCol = (col == 0) ? theme.sundayText : theme.textSecondary;
            m_text.Draw(
                m_canvas, wLabel, static_cast<UINT32>(wcslen(wLabel)), m_fmtWeekday,
                static_cast<float>(m_metrics.gridColX[col]),
                static_cast<float>(m_metrics.weekdaysRect.top) + oy,
                static_cast<float>(m_metrics.gridColX[col + 1]),
                static_cast<float>(m_metrics.weekdaysRect.bottom) + oy,
                wCol, cAlpha * (col == 0 ? 0.85f : 1.0f)
            );
        }

        // 42-cell grid with Indonesian holiday red/amber dots
        const std::vector<CalendarDay> grid = dateService.GenerateCalendarGrid();
        const float radius = static_cast<float>(m_metrics.circleDiameter) * 0.5f;
        const float dotR = 2.0f * dpiScale;

        for (int i = 0; i < 42 && i < static_cast<int>(grid.size()); ++i) {
            const auto& cell = grid[i];
            const int col = i % 7;
            const int row = i / 7;

            const float cl = static_cast<float>(m_metrics.gridColX[col]);
            const float ct = static_cast<float>(m_metrics.gridRect.top + row * m_metrics.cellHeight) + oy;
            const float cr = static_cast<float>(m_metrics.gridColX[col + 1]);
            const float cb = ct + static_cast<float>(m_metrics.cellHeight);
            const float cx = (cl + cr) * 0.5f;
            const float cy = (ct + cb) * 0.5f;
            const bool isHovered = (i == state.hoveredCellIndex);

            const HolidayKind hKind = holidayService.GetKind(cell.year, cell.month, cell.day);
            const bool isNational = (hKind == HolidayKind::National);
            const bool isLeave = (hKind == HolidayKind::CollectiveLeave);
            const bool hasDot = (isNational || isLeave);

            RgbaColor textColor = theme.textPrimary;
            IDWriteTextFormat* fmt = m_fmtDate;

            if (cell.isToday) {
                const float glowR = radius + (isHovered ? 3.5f : 2.2f) * dpiScale;
                m_canvas.FillGlow(cx, cy, glowR, theme.accentGlow, cAlpha * (isHovered ? 1.2f : 0.85f));
                m_canvas.FillCircle(cx, cy, radius, theme.accentFill, cAlpha);
                textColor = theme.accentText;
                fmt = m_fmtDateBold;
            } else if ((cell.isSunday || isNational) && cell.isCurrentMonth) {
                if (isHovered) {
                    m_canvas.FillCircle(cx, cy, radius, theme.sundayHoverFill, cAlpha * hAlpha);
                    textColor = theme.sundayHoverText;
                } else {
                    textColor = theme.sundayText;
                }
            } else {
                if (isHovered) {
                    m_canvas.FillCircle(cx, cy, radius, theme.hoverFill, cAlpha * hAlpha);
                    textColor = cell.isCurrentMonth ? theme.textPrimary : theme.textFaintHover;
                } else {
                    textColor = cell.isCurrentMonth ? theme.textPrimary : theme.textFaint;
                }
            }

            // Shift number slightly up if a holiday dot sits beneath it
            const float textShiftY = hasDot ? (-2.2f * dpiScale) : 0.0f;
            const std::wstring dayStr = std::to_wstring(cell.day);
            m_text.Draw(
                m_canvas, dayStr.c_str(), static_cast<UINT32>(dayStr.length()), fmt,
                cl, ct + textShiftY, cr, cb + textShiftY, textColor, cAlpha
            );

            // Holiday indicator dot
            if (hasDot) {
                const float dotY = cy + (cell.isToday ? (radius - 3.6f * dpiScale) : (9.5f * dpiScale));
                const RgbaColor& dotColor = isNational ? theme.holidayDot : theme.leaveDot;
                const float dotAlpha = cAlpha * (cell.isCurrentMonth ? 1.0f : 0.42f);
                m_canvas.FillCircle(cx, dotY, dotR, dotColor, dotAlpha);
            }
        }

        // Indonesian Holiday Legend Section below grid
        if (m_metrics.holidayRowCount > 0) {
            m_canvas.FillHairlineFade(
                static_cast<float>(m_metrics.holidayDividerRect.left),
                static_cast<float>(m_metrics.holidayDividerRect.top) + oy,
                static_cast<float>(m_metrics.holidayDividerRect.right),
                static_cast<float>(m_metrics.holidayDividerRect.bottom) + oy,
                theme.divider, cAlpha
            );

            const auto grouped = GroupMonthHolidays(
                holidayService, dateService.GetViewYear(), dateService.GetViewMonth(), state.isIndonesian
            );

            const float legDotR = 2.8f * dpiScale;
            for (int r = 0; r < static_cast<int>(grouped.size()) && r < m_metrics.holidayRowCount; ++r) {
                const auto& gh = grouped[r];
                const float rt = static_cast<float>(m_metrics.holidayListRect.top + r * m_metrics.holidayRowHeight) + oy;
                const float rb = rt + static_cast<float>(m_metrics.holidayRowHeight);
                const float rcy = (rt + rb) * 0.5f;
                const float dotCx = static_cast<float>(m_metrics.holidayListRect.left) + legDotR + 1.0f * dpiScale;

                const RgbaColor& dCol = (gh.kind == HolidayKind::National) ? theme.holidayDot : theme.leaveDot;
                m_canvas.FillCircle(dotCx, rcy, legDotR, dCol, cAlpha);

                const float dateLeft = dotCx + legDotR + 7.0f * dpiScale;
                const float dateW = m_text.MeasureWidth(gh.dateLabel.c_str(), static_cast<UINT32>(gh.dateLabel.length()), m_fmtSmallBold);
                m_text.Draw(
                    m_canvas, gh.dateLabel.c_str(), static_cast<UINT32>(gh.dateLabel.length()), m_fmtSmallBold,
                    dateLeft, rt, dateLeft + dateW + 4.0f * dpiScale, rb,
                    (gh.kind == HolidayKind::National) ? theme.sundayText : theme.leaveText, cAlpha
                );

                const std::wstring sepName = L" \u00B7 " + gh.name;
                m_text.Draw(
                    m_canvas, sepName.c_str(), static_cast<UINT32>(sepName.length()), m_fmtHolidayName,
                    dateLeft + dateW + 1.0f * dpiScale, rt,
                    static_cast<float>(m_metrics.holidayListRect.right), rb,
                    theme.textSecondary, cAlpha * 1.15f
                );
            }
        }
    } else if (state.viewMode == CalendarViewMode::Months || state.viewMode == CalendarViewMode::Years) {
        const float insetX = ScaleF(4.0f, m_metrics.dpi);
        const float insetY = ScaleF(7.0f, m_metrics.dpi);
        const float pillRadius = ScaleF(10.0f, m_metrics.dpi);

        for (int i = 0; i < 12; ++i) {
            const int col = i % 4;
            const int row = i / 4;

            const float pl = static_cast<float>(m_metrics.selectorColX[col]) + insetX;
            const float pt = static_cast<float>(m_metrics.selectorGridRect.top + row * m_metrics.selectorCellHeight) + insetY + oy;
            const float pr = static_cast<float>(m_metrics.selectorColX[col + 1]) - insetX;
            const float pb = static_cast<float>(m_metrics.selectorGridRect.top + (row + 1) * m_metrics.selectorCellHeight) - insetY + oy;

            bool isSelected = false;
            bool isCurrentReal = false;
            std::wstring label;

            if (state.viewMode == CalendarViewMode::Months) {
                int m = i + 1;
                label = L10n::MonthShort(state.isIndonesian, m);
                isSelected = (state.selectorYear == dateService.GetViewYear() && m == dateService.GetViewMonth());
                isCurrentReal = (state.selectorYear == dateService.GetCurrentYear() && m == dateService.GetCurrentMonth());
            } else {
                int y = state.yearPageStart + i;
                label = std::to_wstring(y);
                isSelected = (y == state.selectorYear);
                isCurrentReal = (y == dateService.GetCurrentYear());
            }

            const bool isPressed = (i == state.pressedSelectorIndex);
            const bool isHovered = (i == state.hoveredSelectorIndex);
            const bool isFocused = (i == state.focusedSelectorIndex);

            RgbaColor textColor = theme.textPrimary;
            IDWriteTextFormat* fmt = m_fmtDate;

            if (isSelected) {
                m_canvas.FillRoundRect(pl, pt, pr, pb, pillRadius, theme.accentFill, cAlpha);
                textColor = theme.accentText;
                fmt = m_fmtDateBold;
            } else if (isPressed) {
                m_canvas.FillRoundRect(pl, pt, pr, pb, pillRadius, theme.pressedFill, cAlpha);
            } else if (isHovered || isFocused) {
                m_canvas.FillRoundRect(pl, pt, pr, pb, pillRadius, theme.hoverFill, cAlpha * (isHovered ? hAlpha : 1.0f));
            } else {
                m_canvas.FillRoundRect(pl, pt, pr, pb, pillRadius, theme.selectorIdleFill, cAlpha);
            }

            if (!isSelected && isCurrentReal) {
                m_canvas.StrokeRoundRect(pl, pt, pr, pb, pillRadius, 1.15f * dpiScale, theme.accentOutline, cAlpha);
                textColor = theme.accentFill;
                fmt = m_fmtDateBold;
            }

            m_text.Draw(m_canvas, label.c_str(), static_cast<UINT32>(label.length()), fmt,
                        pl, pt, pr, pb, textColor, cAlpha);
        }
    } else if (state.viewMode == CalendarViewMode::Settings) {
        const float sLeft = static_cast<float>(m_metrics.paddingH);
        const float sRight = static_cast<float>(width - m_metrics.paddingH);
        const float segTrackR = 10.0f * dpiScale;
        const float segPillR = 8.0f * dpiScale;
        const float cardR = 10.0f * dpiScale;

        // 1. Language
        {
            const float labelTop = static_cast<float>(m_metrics.settingsLangRects[0].top - Scale(23, m_metrics.dpi)) + oy;
            const wchar_t* lbl = L10n::Text(state.isIndonesian, L10n::TextId::Language);
            m_text.Draw(m_canvas, lbl, static_cast<UINT32>(wcslen(lbl)), m_fmtSmallBold,
                        sLeft, labelTop, sRight, labelTop + ScaleF(17.0f, m_metrics.dpi), theme.textSecondary, cAlpha);

            const float trackTop = static_cast<float>(m_metrics.settingsLangRects[0].top - Scale(3, m_metrics.dpi)) + oy;
            const float trackBot = static_cast<float>(m_metrics.settingsLangRects[0].bottom + Scale(3, m_metrics.dpi)) + oy;
            m_canvas.FillRoundRect(sLeft, trackTop, sRight, trackBot, segTrackR, theme.segmentTrack, cAlpha);

            const bool activeArr[2] = { state.isIndonesian, !state.isIndonesian };
            const L10n::TextId ids[2] = { L10n::TextId::LangIndonesian, L10n::TextId::LangEnglish };
            const SettingsHit hits[2] = { SettingsHit::LangId, SettingsHit::LangEn };

            for (int i = 0; i < 2; ++i) {
                const auto& r = m_metrics.settingsLangRects[i];
                const bool active = activeArr[i];
                const bool hov = (state.hoveredSettingsItem == hits[i]);
                if (active) {
                    m_canvas.FillRoundRect(static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                                           static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                                           segPillR, theme.accentFill, cAlpha);
                } else if (hov) {
                    m_canvas.FillRoundRect(static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                                           static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                                           segPillR, theme.hoverFill, cAlpha);
                }
                const wchar_t* txt = L10n::Text(state.isIndonesian, ids[i]);
                m_text.Draw(m_canvas, txt, static_cast<UINT32>(wcslen(txt)),
                            active ? m_fmtSmallCenterBold : m_fmtSmallCenter,
                            static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                            static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                            active ? theme.accentText : theme.textPrimary, cAlpha);
            }
        }

        // 2. Toggle Cards (Show on hover & Run at startup)
        auto drawToggleCard = [&](const RECT& r, L10n::TextId textId, bool isOn, bool isHov) {
            m_canvas.FillRoundRect(
                static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                cardR, isHov ? theme.hoverFill : theme.cardFill, cAlpha
            );
            const wchar_t* txt = L10n::Text(state.isIndonesian, textId);
            m_text.Draw(
                m_canvas, txt, static_cast<UINT32>(wcslen(txt)), m_fmtSmall,
                static_cast<float>(r.left) + 12.0f * dpiScale, static_cast<float>(r.top) + oy,
                static_cast<float>(r.right) - 52.0f * dpiScale, static_cast<float>(r.bottom) + oy,
                theme.textPrimary, cAlpha
            );
            const float cy = (static_cast<float>(r.top + r.bottom) * 0.5f) + oy;
            DrawToggleSwitch(static_cast<float>(r.right) - 10.0f * dpiScale, cy, isOn, theme, cAlpha, dpiScale);
        };

        drawToggleCard(m_metrics.settingsHoverRect, L10n::TextId::ShowOnHover,
                       state.showOnHover, state.hoveredSettingsItem == SettingsHit::ToggleHover);
        drawToggleCard(m_metrics.settingsStartupRect, L10n::TextId::RunAtStartup,
                       state.runAtStartup, state.hoveredSettingsItem == SettingsHit::ToggleStartup);

        // 4. Exit button
        {
            const auto& r = m_metrics.settingsExitRect;
            const bool hov = (state.hoveredSettingsItem == SettingsHit::ExitApp);
            m_canvas.FillRoundRect(
                static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                cardR, hov ? theme.sundayHoverFill : theme.cardFill, cAlpha
            );
            const wchar_t* txt = L10n::Text(state.isIndonesian, L10n::TextId::Exit);
            m_text.Draw(
                m_canvas, txt, static_cast<UINT32>(wcslen(txt)), m_fmtSmallCenterBold,
                static_cast<float>(r.left), static_cast<float>(r.top) + oy,
                static_cast<float>(r.right), static_cast<float>(r.bottom) + oy,
                theme.exitText, cAlpha
            );
        }
    }

    m_canvas.ResetClip();

    // 6. Footer Hairline Divider
    m_canvas.FillHairlineFade(
        static_cast<float>(m_metrics.dividerRect.left),
        static_cast<float>(m_metrics.dividerRect.top),
        static_cast<float>(m_metrics.dividerRect.right),
        static_cast<float>(m_metrics.dividerRect.bottom),
        theme.divider, wAlpha
    );

    // 7. Footer: Today date (left) + optional Today pill + Settings gear button (right corner)
    if (state.hoveredFooter) {
        m_canvas.FillRoundRect(
            static_cast<float>(m_metrics.footerButtonRect.left),
            static_cast<float>(m_metrics.footerButtonRect.top),
            static_cast<float>(m_metrics.footerButtonRect.right),
            static_cast<float>(m_metrics.footerButtonRect.bottom),
            8.0f * dpiScale, theme.hoverFill, wAlpha * hAlpha
        );
    }

    const float dotR = 3.4f * dpiScale;
    const float dotCx = static_cast<float>(m_metrics.bottomDateRect.left) + dotR + 1.0f * dpiScale;
    const float dotCy = (m_metrics.bottomDateRect.top + m_metrics.bottomDateRect.bottom) * 0.5f;
    m_canvas.FillGlow(dotCx, dotCy, dotR + 3.0f * dpiScale, theme.accentGlow, wAlpha);
    m_canvas.FillCircle(dotCx, dotCy, dotR, theme.accentFill, wAlpha);

    const std::wstring fullDateStr = dateService.GetFormattedFullDate();
    m_text.Draw(
        m_canvas, fullDateStr.c_str(), static_cast<UINT32>(fullDateStr.length()), m_fmtFooter,
        dotCx + dotR + 8.0f * dpiScale,
        static_cast<float>(m_metrics.bottomDateRect.top),
        static_cast<float>(m_metrics.bottomDateRect.right),
        static_cast<float>(m_metrics.bottomDateRect.bottom),
        theme.textPrimary, wAlpha
    );

    // Contextual "Hari ini" / "Today" pill
    const bool isViewingTodayMonth =
        (state.viewMode == CalendarViewMode::Days) &&
        (dateService.GetViewYear() == dateService.GetCurrentYear()) &&
        (dateService.GetViewMonth() == dateService.GetCurrentMonth());

    if (!isViewingTodayMonth && state.viewMode != CalendarViewMode::Settings) {
        const float pr = static_cast<float>(m_metrics.todayPillRect.bottom - m_metrics.todayPillRect.top) * 0.5f;
        m_canvas.FillRoundRect(
            static_cast<float>(m_metrics.todayPillRect.left),
            static_cast<float>(m_metrics.todayPillRect.top),
            static_cast<float>(m_metrics.todayPillRect.right),
            static_cast<float>(m_metrics.todayPillRect.bottom),
            pr, state.hoveredTodayPill ? theme.pressedFill : theme.todayPillBg, wAlpha
        );
        const wchar_t* todayLbl = L10n::Text(state.isIndonesian, L10n::TextId::Today);
        m_text.Draw(
            m_canvas, todayLbl, static_cast<UINT32>(wcslen(todayLbl)), m_fmtSmallCenterBold,
            static_cast<float>(m_metrics.todayPillRect.left),
            static_cast<float>(m_metrics.todayPillRect.top),
            static_cast<float>(m_metrics.todayPillRect.right),
            static_cast<float>(m_metrics.todayPillRect.bottom),
            theme.accentFill, wAlpha
        );
    }

    // Settings gear button in bottom-right corner
    const bool settingsOpen = (state.viewMode == CalendarViewMode::Settings);
    if (settingsOpen || state.hoveredSettings) {
        m_canvas.FillRoundRect(
            static_cast<float>(m_metrics.settingsButtonRect.left),
            static_cast<float>(m_metrics.settingsButtonRect.top),
            static_cast<float>(m_metrics.settingsButtonRect.right),
            static_cast<float>(m_metrics.settingsButtonRect.bottom),
            8.0f * dpiScale, settingsOpen ? theme.pressedFill : theme.hoverFill, wAlpha
        );
    }
    DrawGearIcon(m_metrics.settingsButtonRect, settingsOpen ? theme.accentFill : theme.chevron, wAlpha, dpiScale);

    // 8. Present 32bpp premultiplied BGRA directly to target DC (DWM composites alpha seamlessly!)
    BitBlt(hdc, clientRect.left, clientRect.top, width, height, m_canvas.Dc(), 0, 0, SRCCOPY);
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
    RenderState state{};
    state.hoveredCellIndex = hoveredCellIndex;
    state.hoveredPrev = hoveredPrev;
    state.hoveredNext = hoveredNext;
    state.viewMode = viewMode;
    state.selectorYear = selectorYear;
    state.yearPageStart = yearPageStart;
    state.hoveredHeader = hoveredHeader;
    state.hoveredSelectorIndex = hoveredSelectorIndex;
    state.pressedSelectorIndex = pressedSelectorIndex;
    state.focusedSelectorIndex = focusedSelectorIndex;
    state.hasBackdropBlur = false;
    state.isIndonesian = dateService.IsIndonesian();
    Render(hdc, clientRect, dateService, m_fallbackHolidays, theme, state);
}

} // namespace CalendarFlyout

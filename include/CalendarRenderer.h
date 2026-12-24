#pragma once

#include <windows.h>
#include <dwrite.h>
#include <string>
#include <vector>
#include "Canvas.h"
#include "TextEngine.h"
#include "DateService.h"
#include "HolidayService.h"
#include "ThemeManager.h"

namespace CalendarFlyout {

enum class CalendarViewMode {
    Days,
    Months,
    Years,
    Settings
};

enum class SettingsHit : int {
    None = -1,
    LangId = 0,
    LangEn = 1,
    ToggleHover = 2,
    ToggleStartup = 3,
    ExitApp = 4
};

struct GroupedHoliday {
    std::wstring dateLabel; // e.g. "21–22 Mar" or "25 Des"
    std::wstring name;
    HolidayKind kind{HolidayKind::National};
};

struct RenderState {
    int hoveredCellIndex{-1};
    bool hoveredPrev{false};
    bool hoveredNext{false};
    bool hoveredHeader{false};
    bool hoveredFooter{false};
    bool hoveredTodayPill{false};
    bool hoveredSettings{false};
    int hoveredSelectorIndex{-1};
    int pressedSelectorIndex{-1};
    int focusedSelectorIndex{-1};
    SettingsHit hoveredSettingsItem{SettingsHit::None};

    CalendarViewMode viewMode{CalendarViewMode::Days};
    int selectorYear{2026};
    int yearPageStart{2016};

    // Live settings state displayed inside Settings view
    bool showOnHover{false};
    bool runAtStartup{false};
    bool isIndonesian{true};

    // Visual & animation parameters
    bool hasBackdropBlur{true};
    bool pointerInside{false};
    POINT cursorPos{0, 0};
    float windowOpacity{1.0f};
    float contentOpacity{1.0f};
    float contentOffsetY{0.0f};
    float hoverAnimAlpha{1.0f};
};

struct LayoutMetrics {
    int dpi{96};
    int width{344};
    int height{352};

    int paddingH{18};
    int paddingV{16};

    RECT headerRect{};
    RECT headerButtonRect{};
    RECT prevButtonRect{};
    RECT nextButtonRect{};

    RECT weekdaysRect{};
    RECT gridRect{};
    RECT selectorGridRect{};

    // Indonesian holiday legend below the grid (collapsed when empty)
    RECT holidayDividerRect{};
    RECT holidayListRect{};
    int holidayRowCount{0};
    int holidayRowHeight{20};

    // Settings panel hit rectangles
    RECT settingsLangRects[2]{};  // Indonesia, English
    RECT settingsHoverRect{};
    RECT settingsStartupRect{};
    RECT settingsExitRect{};

    RECT dividerRect{};
    RECT bottomDateRect{};
    RECT footerButtonRect{};
    RECT todayPillRect{};
    RECT settingsButtonRect{};

    int cellWidth{0};
    int cellHeight{0};
    int circleDiameter{0};
    int gridColX[8]{};

    int selectorCellWidth{0};
    int selectorCellHeight{0};
    int selectorColX[5]{};

    int computedHeight{352};
};

class CalendarRenderer {
public:
    CalendarRenderer();
    ~CalendarRenderer();

    void UpdateDpi(int dpi, int windowWidth, int windowHeight, int holidayRowCount = 0);

    // Renders using CPU SDF Canvas + DirectWrite and blits directly to hdc
    void Render(
        HDC hdc,
        const RECT& clientRect,
        const DateService& dateService,
        const HolidayService& holidayService,
        const ThemeColors& theme,
        const RenderState& state
    );

    // Backward-compatible overload for existing tests
    void Render(
        HDC hdc,
        const RECT& clientRect,
        const DateService& dateService,
        const ThemeColors& theme,
        int hoveredCellIndex,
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

    // Releases pixel buffers when window is hidden to minimize idle RAM
    void ReleaseBuffers();

    // Groups holidays for a month into clean compact rows (e.g. "21–22 Mar · Idulfitri")
    static std::vector<GroupedHoliday> GroupMonthHolidays(
        const HolidayService& holidayService,
        int year,
        int month,
        bool indonesian
    );

    const LayoutMetrics& GetMetrics() const { return m_metrics; }
    int HitTestCell(POINT pt) const;
    int HitTestSelectorCell(POINT pt) const;
    bool HitTestHeader(POINT pt) const;
    bool HitTestPrev(POINT pt) const;
    bool HitTestNext(POINT pt) const;
    bool HitTestFooter(POINT pt) const;
    bool HitTestTodayPill(POINT pt) const;
    bool HitTestSettingsButton(POINT pt) const;
    SettingsHit HitTestSettingsItem(POINT pt) const;

private:
    bool EnsureTextFormats();
    void ReleaseTextFormats();
    void CalculateLayout(int width, int height, int holidayRowCount);

    void DrawUpDownChevron(const RECT& rc, bool isUp, const RgbaColor& color, float alpha, float strokeW);
    void DrawHeaderCaret(float cx, float cy, bool pointUp, const RgbaColor& color, float alpha, float scale);
    void DrawBackArrow(float cx, float cy, const RgbaColor& color, float alpha, float scale);
    void DrawGearIcon(const RECT& rc, const RgbaColor& color, float alpha, float scale);
    void DrawToggleSwitch(float rightX, float cy, bool on, const ThemeColors& theme, float alpha, float scale);

    LayoutMetrics m_metrics;
    Canvas m_canvas;
    TextEngine m_text;
    HolidayService m_fallbackHolidays;

    IDWriteTextFormat* m_fmtHeader{nullptr};
    IDWriteTextFormat* m_fmtWeekday{nullptr};
    IDWriteTextFormat* m_fmtDate{nullptr};
    IDWriteTextFormat* m_fmtDateBold{nullptr};
    IDWriteTextFormat* m_fmtFooter{nullptr};
    IDWriteTextFormat* m_fmtSmall{nullptr};
    IDWriteTextFormat* m_fmtSmallBold{nullptr};
    IDWriteTextFormat* m_fmtSmallCenter{nullptr};
    IDWriteTextFormat* m_fmtSmallCenterBold{nullptr};
    IDWriteTextFormat* m_fmtHolidayName{nullptr};
    int m_lastFormatDpi{0};
};

} // namespace CalendarFlyout

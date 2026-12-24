#pragma once

#include <windows.h>
#include <memory>
#include "DateService.h"
#include "HolidayService.h"
#include "ThemeManager.h"
#include "CalendarRenderer.h"

namespace CalendarFlyout {

enum class PopupOpenSource {
    None,
    Hover,
    Click
};

class CalendarWindow {
public:
    CalendarWindow(HINSTANCE hInstance);
    ~CalendarWindow();

    bool Create();
    void Show(bool show, PopupOpenSource source = PopupOpenSource::Click, const RECT* trayIconRect = nullptr);
    bool IsVisible() const;
    HWND GetHwnd() const { return m_hwnd; }
    void SetControllerHwnd(HWND hwnd) { m_controllerHwnd = hwnd; }

    void PositionNearTray(const RECT* trayIconRect = nullptr, POINT fallbackPt = {0, 0});
    static POINT ComputeFlyoutPosition(
        const RECT& rcWork,
        UINT edge,
        const RECT* anchorRect,
        int winW,
        int winH,
        int dpi
    );
    void Refresh();

    DateService& GetDateService() { return m_dateService; }
    HolidayService& GetHolidayService() { return m_holidayService; }
    ThemeManager& GetThemeManager() { return m_themeManager; }
    CalendarRenderer& GetRenderer() { return m_renderer; }
    ULONGLONG GetLastDismissTime() const { return m_lastDismissTime; }
    PopupOpenSource GetOpenSource() const { return m_openSource; }
    bool IsPointerInside() const { return m_isPointerInside; }

    void SetIndonesian(bool indonesian);
    bool IsIndonesian() const { return m_dateService.IsIndonesian(); }
    void SyncSettingsState(bool showOnHover, bool runAtStartup);

    // Testing and preview helpers
    void SetHoverCellForTest(int cellIndex);
    void SetHoverChevronsForTest(bool prev, bool next) { m_hoveredPrev = prev; m_hoveredNext = next; Refresh(); }
    void SetViewModeForTest(CalendarViewMode mode);
    void CaptureToFile(const std::wstring& outPngOrBmpPath);
    void ApplyThemeChange();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void OnPaint(HWND hwnd);
    void UpdateDwmAttributes();
    void RecalculateSizeAndDpi(UINT targetDpi = 0, bool keepAnchorEdge = false);
    int ComputeActiveHolidayRows() const;
    void NavigateStep(bool previous);
    void ConfirmSelectorItem(int index);
    void JumpToToday();
    void RefreshHoverAtCursor(HWND hwnd);
    void HandleSettingsClick(SettingsHit hit);

    // Animation helpers
    bool AreAnimationsEnabled() const;
    void StartEntranceAnimation();
    void StartContentSlideAnimation(bool slideFromTop);
    void StartViewFadeAnimation();
    void StartHoverAnimation();
    void EnsureAnimTimer();
    void StopAnimTimer();
    void StepAnimations();
    bool IsViewingTodayMonth() const;
    RenderState BuildRenderState() const;

    HINSTANCE m_hInstance{nullptr};
    HWND m_hwnd{nullptr};
    HWND m_controllerHwnd{nullptr};
    DateService m_dateService;
    HolidayService m_holidayService;
    ThemeManager m_themeManager;
    CalendarRenderer m_renderer;

    CalendarViewMode m_viewMode{CalendarViewMode::Days};
    int m_selectorYear{2026};
    int m_yearPageStart{2016};

    int m_hoveredCellIndex{-1};
    bool m_hoveredPrev{false};
    bool m_hoveredNext{false};
    bool m_hoveredHeader{false};
    bool m_hoveredFooter{false};
    bool m_hoveredTodayPill{false};
    bool m_hoveredSettings{false};
    int m_hoveredSelectorIndex{-1};
    int m_pressedSelectorIndex{-1};
    int m_focusedSelectorIndex{-1};
    SettingsHit m_hoveredSettingsItem{SettingsHit::None};

    bool m_showOnHoverState{false};
    bool m_runAtStartupState{false};

    int m_wheelDeltaAccumulator{0};
    ULONGLONG m_lastWheelTime{0};
    ULONGLONG m_lastTouchpadNavTime{0};

    bool m_isMouseTracking{false};
    bool m_isPointerInside{false};
    POINT m_cursorPos{0, 0};
    int m_currentDpi{96};
    UINT m_lastTaskbarEdge{3}; // ABE_BOTTOM
    ULONGLONG m_lastDismissTime{0};
    PopupOpenSource m_openSource{PopupOpenSource::None};
    bool m_hasBackdropBlur{false};

    // On-demand locked 60fps animation state (QueryPerformanceCounter ms)
    static double NowMs();
    bool m_animTimerActive{false};
    double m_entranceStartMs{0.0};
    bool m_entranceActive{false};
    float m_windowOpacity{1.0f};

    double m_contentAnimStartMs{0.0};
    bool m_contentAnimActive{false};
    float m_contentStartOffsetY{0.0f};
    float m_contentOpacity{1.0f};
    float m_contentOffsetY{0.0f};

    double m_hoverAnimStartMs{0.0};
    bool m_hoverAnimActive{false};
    float m_hoverAnimAlpha{1.0f};
};

} // namespace CalendarFlyout

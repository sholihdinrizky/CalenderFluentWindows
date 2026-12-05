#pragma once

#include <windows.h>
#include <memory>
#include "DateService.h"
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
    ThemeManager& GetThemeManager() { return m_themeManager; }
    CalendarRenderer& GetRenderer() { return m_renderer; }
    ULONGLONG GetLastDismissTime() const { return m_lastDismissTime; }
    PopupOpenSource GetOpenSource() const { return m_openSource; }
    bool IsPointerInside() const { return m_isPointerInside; }

    // Testing and preview helpers for Phase 3 and 4
    void SetHoverCellForTest(int cellIndex);
    void SetHoverChevronsForTest(bool prev, bool next) { m_hoveredPrev = prev; m_hoveredNext = next; Refresh(); }
    void CaptureToFile(const std::wstring& outPngOrBmpPath);
    void ApplyThemeChange();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void OnPaint(HWND hwnd);
    void UpdateDwmAttributes();
    void RecalculateSizeAndDpi(UINT targetDpi = 0);
    void NavigateStep(bool previous);
    void ConfirmSelectorItem(int index);
    void RefreshHoverAtCursor(HWND hwnd);

    HINSTANCE m_hInstance{nullptr};
    HWND m_hwnd{nullptr};
    HWND m_controllerHwnd{nullptr};
    DateService m_dateService;
    ThemeManager m_themeManager;
    CalendarRenderer m_renderer;

    CalendarViewMode m_viewMode{CalendarViewMode::Days};
    int m_selectorYear{2026};
    int m_yearPageStart{2016};

    int m_hoveredCellIndex{-1};
    bool m_hoveredPrev{false};
    bool m_hoveredNext{false};
    bool m_hoveredHeader{false};
    int m_hoveredSelectorIndex{-1};
    int m_pressedSelectorIndex{-1};
    int m_focusedSelectorIndex{-1};

    int m_wheelDeltaAccumulator{0};
    ULONGLONG m_lastWheelTime{0};
    ULONGLONG m_lastTouchpadNavTime{0};

    bool m_isMouseTracking{false};
    bool m_isPointerInside{false};
    int m_currentDpi{96};
    ULONGLONG m_lastDismissTime{0};
    PopupOpenSource m_openSource{PopupOpenSource::None};
};

} // namespace CalendarFlyout

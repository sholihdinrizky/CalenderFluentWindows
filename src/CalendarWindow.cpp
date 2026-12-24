#include "CalendarWindow.h"
#include "Constants.h"
#include "Resource.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <vector>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

#ifndef DWMSBT_NONE
#define DWMSBT_NONE 1
#endif

#ifndef DWMSBT_TRANSIENTWINDOW
#define DWMSBT_TRANSIENTWINDOW 3
#endif

namespace CalendarFlyout {

namespace {
    constexpr const wchar_t* POPUP_CLASS_NAME = L"CalendarFlyout_PopupWindow";
    constexpr UINT_PTR TIMER_ANIMATION = 100;
    constexpr UINT ANIM_FRAME_MS = 15; // locked 60fps+ with 1ms timer resolution
    constexpr float ENTRANCE_DURATION_MS = 190.0f;
    constexpr float CONTENT_DURATION_MS = 210.0f;
    constexpr float HOVER_DURATION_MS = 120.0f;

    float EaseOutCubic(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        float inv = 1.0f - t;
        return 1.0f - inv * inv * inv;
    }

    UINT GetWindowDpi(HWND hwnd) {
        HMODULE hUser = GetModuleHandleW(L"user32.dll");
        if (hUser) {
            using GetDpiFn = UINT(WINAPI*)(HWND);
            auto pfn = reinterpret_cast<GetDpiFn>(reinterpret_cast<void*>(GetProcAddress(hUser, "GetDpiForWindow")));
            if (pfn && hwnd) {
                UINT dpi = pfn(hwnd);
                if (dpi > 0) return dpi;
            }
        }
        HDC hdc = GetDC(nullptr);
        int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(nullptr, hdc);
        return (dpi > 0) ? dpi : 96;
    }

    struct AccentPolicy {
        int accentState;
        int accentFlags;
        DWORD gradientColor;
        int animationId;
    };

    struct WindowCompositionAttribData {
        int attrib;
        PVOID pvData;
        SIZE_T cbData;
    };

    bool TryApplyLiquidGlassBlur(HWND hwnd, bool isDark) {
        HMODULE hUser = GetModuleHandleW(L"user32.dll");
        if (!hUser) return false;
        using SetWcaFn = BOOL(WINAPI*)(HWND, WindowCompositionAttribData*);
        auto pfn = reinterpret_cast<SetWcaFn>(
            reinterpret_cast<void*>(GetProcAddress(hUser, "SetWindowCompositionAttribute"))
        );
        if (!pfn) return false;

        // Ultra-clear macOS Liquid Glass blur behind (AABBGGRR):
        // Low alpha lets desktop wallpaper glow right through in both Dark and Light mode.
        DWORD tint = isDark ? 0x2A14100Eu : 0x12F5F7FAu;

        AccentPolicy policy{};
        policy.accentState = 4; // ACCENT_ENABLE_ACRYLICBLURBEHIND
        policy.accentFlags = 2; // Accent border
        policy.gradientColor = tint;

        WindowCompositionAttribData data{};
        data.attrib = 19; // WCA_ACCENT_POLICY
        data.pvData = &policy;
        data.cbData = sizeof(policy);
        return pfn(hwnd, &data) != FALSE;
    }
}

CalendarWindow::CalendarWindow(HINSTANCE hInstance)
    : m_hInstance(hInstance) {
}

CalendarWindow::~CalendarWindow() {
    StopAnimTimer();
    m_renderer.ReleaseBuffers();
    if (m_hwnd != nullptr) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(POPUP_CLASS_NAME, m_hInstance);
}

bool CalendarWindow::Create() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = m_hInstance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = POPUP_CLASS_NAME;

    RegisterClassExW(&wc);

    m_currentDpi = GetWindowDpi(nullptr);
    int width = MulDiv(344, m_currentDpi, 96);
    m_renderer.UpdateDpi(m_currentDpi, width, 0, ComputeActiveHolidayRows());
    int height = m_renderer.GetMetrics().computedHeight;

    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        POPUP_CLASS_NAME,
        L"CalendarFlyout",
        WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, width, height,
        nullptr,
        nullptr,
        m_hInstance,
        this
    );

    if (m_hwnd == nullptr) {
        return false;
    }

    UpdateDwmAttributes();
    m_renderer.UpdateDpi(m_currentDpi, width, height, ComputeActiveHolidayRows());

    return true;
}

void CalendarWindow::UpdateDwmAttributes() {
    if (!m_hwnd) return;

    DWORD cornerPref = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    BOOL isDark = m_themeManager.IsDarkMode() ? TRUE : FALSE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &isDark, sizeof(isDark));

    MARGINS margins = { -1, -1, -1, -1 };
    HRESULT hrFrame = DwmExtendFrameIntoClientArea(m_hwnd, &margins);

    // Disable Windows' heavy opaque system backdrop so our ultra-clear Liquid Glass blur takes effect
    DWORD noneBackdrop = DWMSBT_NONE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &noneBackdrop, sizeof(noneBackdrop));

    if (SUCCEEDED(hrFrame) && TryApplyLiquidGlassBlur(m_hwnd, m_themeManager.IsDarkMode())) {
        m_hasBackdropBlur = true;
    } else {
        DWORD transientBackdrop = DWMSBT_TRANSIENTWINDOW;
        HRESULT hrBackdrop = DwmSetWindowAttribute(
            m_hwnd,
            DWMWA_SYSTEMBACKDROP_TYPE,
            &transientBackdrop,
            sizeof(transientBackdrop)
        );
        m_hasBackdropBlur = (SUCCEEDED(hrFrame) && SUCCEEDED(hrBackdrop));
    }
}

void CalendarWindow::SetIndonesian(bool indonesian) {
    m_dateService.SetIndonesian(indonesian);
    RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
    Refresh();
}

void CalendarWindow::SyncSettingsState(bool showOnHover, bool runAtStartup) {
    m_showOnHoverState = showOnHover;
    m_runAtStartupState = runAtStartup;
    if (IsVisible() && m_viewMode == CalendarViewMode::Settings) {
        Refresh();
    }
}

int CalendarWindow::ComputeActiveHolidayRows() const {
    if (m_viewMode != CalendarViewMode::Days) return 0;
    const auto grouped = CalendarRenderer::GroupMonthHolidays(
        m_holidayService,
        m_dateService.GetViewYear(),
        m_dateService.GetViewMonth(),
        m_dateService.IsIndonesian()
    );
    return static_cast<int>(grouped.size());
}

void CalendarWindow::RecalculateSizeAndDpi(UINT targetDpi, bool keepAnchorEdge) {
    m_currentDpi = (targetDpi > 0) ? static_cast<int>(targetDpi) : static_cast<int>(GetWindowDpi(m_hwnd));
    const int width = MulDiv(344, m_currentDpi, 96);
    const int rows = ComputeActiveHolidayRows();
    m_renderer.UpdateDpi(m_currentDpi, width, 0, rows);
    const int newH = m_renderer.GetMetrics().computedHeight;

    if (!m_hwnd) return;
    RECT rcOld{};
    GetWindowRect(m_hwnd, &rcOld);
    const int oldW = rcOld.right - rcOld.left;
    const int oldH = rcOld.bottom - rcOld.top;

    if (oldW == width && oldH == newH) return;

    if (keepAnchorEdge && IsVisible()) {
        int newX = rcOld.left;
        int newY = rcOld.top;
        // Keep bottom edge anchored above bottom taskbar when height grows/shrinks
        if (m_lastTaskbarEdge == ABE_BOTTOM) {
            newY = rcOld.bottom - newH;
        }
        HMONITOR hMon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi)) {
            const int margin = MulDiv(8, m_currentDpi, 96);
            if (newY < mi.rcWork.top + margin) newY = mi.rcWork.top + margin;
            if (newY + newH > mi.rcWork.bottom - margin) newY = mi.rcWork.bottom - newH - margin;
        }
        SetWindowPos(m_hwnd, nullptr, newX, newY, width, newH, SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        SetWindowPos(m_hwnd, nullptr, 0, 0, width, newH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void CalendarWindow::PositionNearTray(const RECT* trayIconRect, POINT fallbackPt) {
    RECT anchorRect{};
    bool hasAnchor = false;
    if (trayIconRect != nullptr &&
        (trayIconRect->right > trayIconRect->left || trayIconRect->bottom > trayIconRect->top)) {
        anchorRect = *trayIconRect;
        hasAnchor = true;
    } else if (fallbackPt.x != 0 || fallbackPt.y != 0) {
        anchorRect = {fallbackPt.x, fallbackPt.y, fallbackPt.x, fallbackPt.y};
        hasAnchor = true;
    }

    APPBARDATA abd{};
    abd.cbSize = sizeof(APPBARDATA);
    bool hasTaskbarInfo = (SHAppBarMessage(ABM_GETTASKBARPOS, &abd) != FALSE);

    HMONITOR hMon = nullptr;
    if (hasAnchor) {
        hMon = MonitorFromRect(&anchorRect, MONITOR_DEFAULTTONEAREST);
    } else if (hasTaskbarInfo) {
        hMon = MonitorFromRect(&abd.rc, MONITOR_DEFAULTTONEAREST);
    } else {
        hMon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    }

    UINT monDpi = 0;
    HMODULE hShcore = GetModuleHandleW(L"shcore.dll");
    if (!hShcore) hShcore = LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hShcore && hMon) {
        using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
        auto pfn = reinterpret_cast<GetDpiForMonitorFn>(reinterpret_cast<void*>(GetProcAddress(hShcore, "GetDpiForMonitor")));
        UINT dpiX = 0, dpiY = 0;
        if (pfn && SUCCEEDED(pfn(hMon, 0, &dpiX, &dpiY)) && dpiX > 0) {
            monDpi = dpiX;
        }
    }
    RecalculateSizeAndDpi(monDpi, false);

    RECT rcWin{};
    GetWindowRect(m_hwnd, &rcWin);
    int winW = rcWin.right - rcWin.left;
    int winH = rcWin.bottom - rcWin.top;

    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    GetMonitorInfoW(hMon, &mi);
    const RECT& rcWork = mi.rcWork;
    const RECT& rcMon = mi.rcMonitor;

    UINT edge = ABE_BOTTOM;
    if (hasTaskbarInfo && MonitorFromRect(&abd.rc, MONITOR_DEFAULTTONULL) == hMon) {
        edge = abd.uEdge;
    } else if (rcWork.top > rcMon.top) {
        edge = ABE_TOP;
    } else if (rcWork.left > rcMon.left) {
        edge = ABE_LEFT;
    } else if (rcWork.right < rcMon.right) {
        edge = ABE_RIGHT;
    } else {
        edge = ABE_BOTTOM;
    }
    m_lastTaskbarEdge = edge;

    POINT pos = ComputeFlyoutPosition(
        rcWork,
        edge,
        hasAnchor ? &anchorRect : nullptr,
        winW,
        winH,
        m_currentDpi
    );

    SetWindowPos(m_hwnd, HWND_TOPMOST, pos.x, pos.y, winW, winH, SWP_NOACTIVATE);
}

POINT CalendarWindow::ComputeFlyoutPosition(
    const RECT& rcWork,
    UINT edge,
    const RECT* anchorRect,
    int winW,
    int winH,
    int dpi
) {
    const bool hasAnchor = (anchorRect != nullptr);
    const int gap = MulDiv(12, dpi, 96);
    const int margin = MulDiv(8, dpi, 96);

    int posX = rcWork.right - winW - gap;
    int posY = rcWork.bottom - winH - gap;

    switch (edge) {
    case ABE_TOP:
        posY = hasAnchor ? std::max<int>(rcWork.top + gap, anchorRect->bottom + gap)
                         : (rcWork.top + gap);
        posX = hasAnchor ? ((anchorRect->left + anchorRect->right) / 2 - winW / 2)
                         : (rcWork.right - winW - gap);
        break;
    case ABE_LEFT:
        posX = hasAnchor ? std::max<int>(rcWork.left + gap, anchorRect->right + gap)
                         : (rcWork.left + gap);
        posY = hasAnchor ? anchorRect->top : (rcWork.bottom - winH - gap);
        break;
    case ABE_RIGHT:
        posX = hasAnchor ? std::min<int>(rcWork.right - winW - gap, anchorRect->left - winW - gap)
                         : (rcWork.right - winW - gap);
        posY = hasAnchor ? anchorRect->top : (rcWork.bottom - winH - gap);
        break;
    case ABE_BOTTOM:
    default:
        posY = hasAnchor ? std::min<int>(rcWork.bottom - winH - gap, anchorRect->top - winH - gap)
                         : (rcWork.bottom - winH - gap);
        posX = hasAnchor ? ((anchorRect->left + anchorRect->right) / 2 - winW / 2)
                         : (rcWork.right - winW - gap);
        break;
    }

    if (posX + winW > rcWork.right - margin) posX = rcWork.right - winW - margin;
    if (posX < rcWork.left + margin) posX = rcWork.left + margin;
    if (posY + winH > rcWork.bottom - margin) posY = rcWork.bottom - winH - margin;
    if (posY < rcWork.top + margin) posY = rcWork.top + margin;

    return POINT{posX, posY};
}

bool CalendarWindow::AreAnimationsEnabled() const {
    BOOL enabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0)) {
        return enabled != FALSE;
    }
    return true;
}

double CalendarWindow::NowMs() {
    static LARGE_INTEGER freq = []() {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return (freq.QuadPart > 0) ? (static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart))
                               : static_cast<double>(GetTickCount64());
}

void CalendarWindow::EnsureAnimTimer() {
    if (!m_animTimerActive && m_hwnd) {
        timeBeginPeriod(1);
        m_animTimerActive = (SetTimer(m_hwnd, TIMER_ANIMATION, ANIM_FRAME_MS, nullptr) != 0);
        if (!m_animTimerActive) {
            timeEndPeriod(1);
        }
    }
}

void CalendarWindow::StopAnimTimer() {
    if (m_animTimerActive && m_hwnd) {
        KillTimer(m_hwnd, TIMER_ANIMATION);
        timeEndPeriod(1);
        m_animTimerActive = false;
    }
}

void CalendarWindow::StartEntranceAnimation() {
    if (!AreAnimationsEnabled()) {
        m_entranceActive = false;
        m_windowOpacity = 1.0f;
        m_contentOffsetY = 0.0f;
        return;
    }
    m_entranceStartMs = NowMs();
    m_entranceActive = true;
    m_windowOpacity = 0.20f;
    m_contentStartOffsetY = static_cast<float>(MulDiv(8, m_currentDpi, 96));
    m_contentOffsetY = m_contentStartOffsetY;
    m_contentOpacity = 0.25f;
    m_contentAnimStartMs = m_entranceStartMs;
    m_contentAnimActive = true;
    EnsureAnimTimer();
}

void CalendarWindow::StartContentSlideAnimation(bool slideFromTop) {
    if (!AreAnimationsEnabled()) {
        m_contentAnimActive = false;
        m_contentOpacity = 1.0f;
        m_contentOffsetY = 0.0f;
        return;
    }
    const float dist = static_cast<float>(MulDiv(11, m_currentDpi, 96));
    m_contentStartOffsetY = slideFromTop ? -dist : dist;
    m_contentOffsetY = m_contentStartOffsetY;
    m_contentOpacity = 0.22f;
    m_contentAnimStartMs = NowMs();
    m_contentAnimActive = true;
    EnsureAnimTimer();
}

void CalendarWindow::StartViewFadeAnimation() {
    if (!AreAnimationsEnabled()) {
        m_contentAnimActive = false;
        m_contentOpacity = 1.0f;
        m_contentOffsetY = 0.0f;
        return;
    }
    m_contentStartOffsetY = static_cast<float>(MulDiv(6, m_currentDpi, 96));
    m_contentOffsetY = m_contentStartOffsetY;
    m_contentOpacity = 0.20f;
    m_contentAnimStartMs = NowMs();
    m_contentAnimActive = true;
    EnsureAnimTimer();
}

void CalendarWindow::StartHoverAnimation() {
    if (!AreAnimationsEnabled()) {
        m_hoverAnimActive = false;
        m_hoverAnimAlpha = 1.0f;
        return;
    }
    m_hoverAnimStartMs = NowMs();
    m_hoverAnimActive = true;
    m_hoverAnimAlpha = 0.25f;
    EnsureAnimTimer();
}

void CalendarWindow::StepAnimations() {
    const double now = NowMs();

    if (m_entranceActive) {
        float t = static_cast<float>((now - m_entranceStartMs) / ENTRANCE_DURATION_MS);
        if (t >= 1.0f) {
            m_entranceActive = false;
            m_windowOpacity = 1.0f;
        } else {
            m_windowOpacity = 0.20f + 0.80f * EaseOutCubic(t);
        }
    }

    if (m_contentAnimActive) {
        float t = static_cast<float>((now - m_contentAnimStartMs) / CONTENT_DURATION_MS);
        if (t >= 1.0f) {
            m_contentAnimActive = false;
            m_contentOpacity = 1.0f;
            m_contentOffsetY = 0.0f;
        } else {
            float e = EaseOutCubic(t);
            m_contentOpacity = 0.22f + 0.78f * e;
            m_contentOffsetY = m_contentStartOffsetY * (1.0f - e);
        }
    }

    if (m_hoverAnimActive) {
        float t = static_cast<float>((now - m_hoverAnimStartMs) / HOVER_DURATION_MS);
        if (t >= 1.0f) {
            m_hoverAnimActive = false;
            m_hoverAnimAlpha = 1.0f;
        } else {
            m_hoverAnimAlpha = 0.25f + 0.75f * EaseOutCubic(t);
        }
    }

    if (!m_entranceActive && !m_contentAnimActive && !m_hoverAnimActive) {
        StopAnimTimer();
    }

    Refresh();
}

bool CalendarWindow::IsViewingTodayMonth() const {
    return (m_viewMode == CalendarViewMode::Days) &&
           (m_dateService.GetViewYear() == m_dateService.GetCurrentYear()) &&
           (m_dateService.GetViewMonth() == m_dateService.GetCurrentMonth());
}

RenderState CalendarWindow::BuildRenderState() const {
    RenderState s{};
    s.hoveredCellIndex = m_hoveredCellIndex;
    s.hoveredPrev = m_hoveredPrev;
    s.hoveredNext = m_hoveredNext;
    s.hoveredHeader = m_hoveredHeader;
    s.hoveredFooter = m_hoveredFooter;
    s.hoveredTodayPill = m_hoveredTodayPill && !IsViewingTodayMonth() && (m_viewMode != CalendarViewMode::Settings);
    s.hoveredSettings = m_hoveredSettings;
    s.hoveredSelectorIndex = m_hoveredSelectorIndex;
    s.pressedSelectorIndex = m_pressedSelectorIndex;
    s.focusedSelectorIndex = m_focusedSelectorIndex;
    s.hoveredSettingsItem = m_hoveredSettingsItem;
    s.viewMode = m_viewMode;
    s.selectorYear = m_selectorYear;
    s.yearPageStart = m_yearPageStart;
    s.showOnHover = m_showOnHoverState;
    s.runAtStartup = m_runAtStartupState;
    s.isIndonesian = m_dateService.IsIndonesian();
    s.hasBackdropBlur = m_hasBackdropBlur;
    s.pointerInside = m_isPointerInside;
    s.cursorPos = m_cursorPos;
    s.windowOpacity = m_windowOpacity;
    s.contentOpacity = m_contentOpacity;
    s.contentOffsetY = m_contentOffsetY;
    s.hoverAnimAlpha = m_hoverAnimAlpha;
    return s;
}

void CalendarWindow::Show(bool show, PopupOpenSource source, const RECT* trayIconRect) {
    if (show) {
        if (IsVisible()) {
            if (source == PopupOpenSource::Click) {
                m_openSource = PopupOpenSource::Click;
            }
            return;
        }
        m_openSource = source;
        m_isPointerInside = false;
        m_viewMode = CalendarViewMode::Days;
        m_hoveredCellIndex = -1;
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredHeader = false;
        m_hoveredFooter = false;
        m_hoveredTodayPill = false;
        m_hoveredSettings = false;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = -1;
        m_hoveredSettingsItem = SettingsHit::None;
        m_wheelDeltaAccumulator = 0;

        m_themeManager.RefreshTheme();
        m_dateService.ResetToToday();
        m_selectorYear = m_dateService.GetViewYear();
        m_yearPageStart = (m_selectorYear / 12) * 12;
        UpdateDwmAttributes();

        POINT fallbackPt{};
        if (trayIconRect == nullptr) {
            GetCursorPos(&fallbackPt);
        }
        PositionNearTray(trayIconRect, fallbackPt);

        StartEntranceAnimation();

        InvalidateRect(m_hwnd, nullptr, FALSE);
        ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
        UpdateWindow(m_hwnd);
        SetForegroundWindow(m_hwnd);
        SetFocus(m_hwnd);
    } else {
        if (!IsVisible()) return;
        StopAnimTimer();
        m_entranceActive = false;
        m_contentAnimActive = false;
        m_hoverAnimActive = false;
        m_windowOpacity = 1.0f;
        m_contentOpacity = 1.0f;
        m_contentOffsetY = 0.0f;
        m_hoverAnimAlpha = 1.0f;

        m_viewMode = CalendarViewMode::Days;
        m_hoveredCellIndex = -1;
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredHeader = false;
        m_hoveredFooter = false;
        m_hoveredTodayPill = false;
        m_hoveredSettings = false;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = -1;
        m_hoveredSettingsItem = SettingsHit::None;
        m_wheelDeltaAccumulator = 0;
        m_isMouseTracking = false;
        m_isPointerInside = false;
        m_openSource = PopupOpenSource::None;
        ShowWindow(m_hwnd, SW_HIDE);

        // Release offscreen pixel surfaces and trim working set while idle
        m_renderer.ReleaseBuffers();
        SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
    }
}

bool CalendarWindow::IsVisible() const {
    return (m_hwnd != nullptr) && (IsWindowVisible(m_hwnd) != FALSE);
}

void CalendarWindow::Refresh() {
    if (m_hwnd) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
        UpdateWindow(m_hwnd);
    }
}

void CalendarWindow::ApplyThemeChange() {
    m_themeManager.RefreshTheme();
    UpdateDwmAttributes();
    Refresh();
}

void CalendarWindow::SetHoverCellForTest(int cellIndex) {
    m_hoveredCellIndex = cellIndex;
    m_hoverAnimAlpha = 1.0f;
    Refresh();
}

void CalendarWindow::SetViewModeForTest(CalendarViewMode mode) {
    m_viewMode = mode;
    RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), false);
    Refresh();
}

void CalendarWindow::CaptureToFile(const std::wstring& outPath) {
    if (!m_hwnd) return;

    RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), false);

    RECT rc;
    GetClientRect(m_hwnd, &rc);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;

    HDC hdcScreen = GetDC(m_hwnd);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    HBITMAP hBitmap = CreateCompatibleBitmap(hdcScreen, width, height);
    HGDIOBJ oldBm = SelectObject(hdcMem, hBitmap);

    RenderState s = BuildRenderState();
    s.windowOpacity = 1.0f;
    s.contentOpacity = 1.0f;
    s.contentOffsetY = 0.0f;
    s.hoverAnimAlpha = 1.0f;
    s.hasBackdropBlur = false;

    m_renderer.Render(hdcMem, rc, m_dateService, m_holidayService, m_themeManager.GetColors(), s);

    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = height;
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;

    int rowStride = ((width * 3 + 3) / 4) * 4;
    DWORD imageSize = rowStride * height;
    bih.biSizeImage = imageSize;

    std::vector<BYTE> pixels(imageSize, 0);
    GetDIBits(hdcMem, hBitmap, 0, height, pixels.data(), reinterpret_cast<BITMAPINFO*>(&bih), DIB_RGB_COLORS);

    BITMAPFILEHEADER bfh{};
    bfh.bfType = 0x4D42;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + imageSize;

    std::ofstream file(outPath.c_str(), std::ios::binary);
    if (file.is_open()) {
        file.write(reinterpret_cast<const char*>(&bfh), sizeof(bfh));
        file.write(reinterpret_cast<const char*>(&bih), sizeof(bih));
        file.write(reinterpret_cast<const char*>(pixels.data()), imageSize);
    }

    SelectObject(hdcMem, oldBm);
    DeleteObject(hBitmap);
    DeleteDC(hdcMem);
    ReleaseDC(m_hwnd, hdcScreen);
}

void CalendarWindow::NavigateStep(bool previous) {
    if (m_viewMode == CalendarViewMode::Days) {
        if (previous) {
            m_dateService.NavigatePreviousMonth();
        } else {
            m_dateService.NavigateNextMonth();
        }
        RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
    } else if (m_viewMode == CalendarViewMode::Months) {
        if (previous) {
            if (m_selectorYear > 1900) m_selectorYear--;
        } else {
            if (m_selectorYear < 2100) m_selectorYear++;
        }
    } else if (m_viewMode == CalendarViewMode::Years) {
        if (previous) {
            if (m_yearPageStart - 12 >= 1900) m_yearPageStart -= 12;
        } else {
            if (m_yearPageStart + 12 <= 2100) m_yearPageStart += 12;
        }
    }
    StartContentSlideAnimation(previous);
}

void CalendarWindow::ConfirmSelectorItem(int index) {
    if (index < 0 || index >= 12) return;

    if (m_viewMode == CalendarViewMode::Months) {
        int selectedMonth = index + 1;
        m_dateService.SetViewDate(m_selectorYear, selectedMonth);
        m_viewMode = CalendarViewMode::Days;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = -1;
        RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
        StartViewFadeAnimation();
    } else if (m_viewMode == CalendarViewMode::Years) {
        m_selectorYear = m_yearPageStart + index;
        m_viewMode = CalendarViewMode::Months;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = m_dateService.GetViewMonth() - 1;
        StartViewFadeAnimation();
    }
}

void CalendarWindow::JumpToToday() {
    bool alreadyThere = IsViewingTodayMonth();
    m_dateService.ResetToToday();
    m_viewMode = CalendarViewMode::Days;
    m_selectorYear = m_dateService.GetViewYear();
    m_yearPageStart = (m_selectorYear / 12) * 12;
    m_hoveredSelectorIndex = -1;
    m_pressedSelectorIndex = -1;
    m_focusedSelectorIndex = -1;
    m_hoveredSettingsItem = SettingsHit::None;
    RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
    if (!alreadyThere) {
        StartViewFadeAnimation();
    }
}

void CalendarWindow::HandleSettingsClick(SettingsHit hit) {
    switch (hit) {
    case SettingsHit::LangId:
        SetIndonesian(true);
        if (m_controllerHwnd) PostMessageW(m_controllerHwnd, WM_COMMAND, IDM_SETTINGS_LANG_ID, 0);
        break;
    case SettingsHit::LangEn:
        SetIndonesian(false);
        if (m_controllerHwnd) PostMessageW(m_controllerHwnd, WM_COMMAND, IDM_SETTINGS_LANG_EN, 0);
        break;
    case SettingsHit::ToggleHover:
        m_showOnHoverState = !m_showOnHoverState;
        if (m_controllerHwnd) PostMessageW(m_controllerHwnd, WM_COMMAND, IDM_TRAY_HOVER, 0);
        Refresh();
        break;
    case SettingsHit::ToggleStartup:
        m_runAtStartupState = !m_runAtStartupState;
        if (m_controllerHwnd) PostMessageW(m_controllerHwnd, WM_COMMAND, IDM_TRAY_STARTUP, 0);
        Refresh();
        break;
    case SettingsHit::ExitApp:
        if (m_controllerHwnd) PostMessageW(m_controllerHwnd, WM_COMMAND, IDM_TRAY_EXIT, 0);
        break;
    case SettingsHit::None:
    default:
        break;
    }
}

void CalendarWindow::RefreshHoverAtCursor(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    ScreenToClient(hwnd, &pt);
    RECT rcClient{};
    GetClientRect(hwnd, &rcClient);
    if (!PtInRect(&rcClient, pt)) {
        m_hoveredCellIndex = -1;
        m_hoveredSelectorIndex = -1;
        m_hoveredHeader = false;
        m_hoveredFooter = false;
        m_hoveredTodayPill = false;
        m_hoveredSettings = false;
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredSettingsItem = SettingsHit::None;
        return;
    }
    m_cursorPos = pt;
    m_hoveredSettings = m_renderer.HitTestSettingsButton(pt);
    m_hoveredFooter = m_renderer.HitTestFooter(pt);
    m_hoveredTodayPill = (!IsViewingTodayMonth() && m_viewMode != CalendarViewMode::Settings) && m_renderer.HitTestTodayPill(pt);

    if (m_viewMode == CalendarViewMode::Settings) {
        m_hoveredHeader = m_renderer.HitTestHeader(pt);
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredCellIndex = -1;
        m_hoveredSelectorIndex = -1;
        m_hoveredSettingsItem = m_renderer.HitTestSettingsItem(pt);
    } else {
        m_hoveredSettingsItem = SettingsHit::None;
        m_hoveredPrev = m_renderer.HitTestPrev(pt);
        m_hoveredNext = m_renderer.HitTestNext(pt);
        m_hoveredHeader = (m_viewMode != CalendarViewMode::Years) && m_renderer.HitTestHeader(pt);
        if (m_viewMode == CalendarViewMode::Days) {
            m_hoveredCellIndex = m_renderer.HitTestCell(pt);
            m_hoveredSelectorIndex = -1;
        } else {
            m_hoveredCellIndex = -1;
            m_hoveredSelectorIndex = m_renderer.HitTestSelectorCell(pt);
        }
    }
}

LRESULT CALLBACK CalendarWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    CalendarWindow* pThis = nullptr;
    if (msg == WM_NCCREATE) {
        auto cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        pThis = static_cast<CalendarWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    } else {
        pThis = reinterpret_cast<CalendarWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (pThis != nullptr) {
        return pThis->HandleMessage(hwnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CalendarWindow::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) {
            m_lastDismissTime = GetTickCount64();
            Show(false);
        } else {
            SetFocus(hwnd);
        }
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_ANIMATION) {
            StepAnimations();
            return 0;
        }
        break;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            if (m_viewMode == CalendarViewMode::Settings) {
                m_viewMode = CalendarViewMode::Days;
                m_hoveredSettingsItem = SettingsHit::None;
                RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
                StartViewFadeAnimation();
                RefreshHoverAtCursor(hwnd);
                Refresh();
            } else if (m_viewMode == CalendarViewMode::Years) {
                m_viewMode = CalendarViewMode::Months;
                m_pressedSelectorIndex = -1;
                m_focusedSelectorIndex = m_dateService.GetViewMonth() - 1;
                StartViewFadeAnimation();
                RefreshHoverAtCursor(hwnd);
                Refresh();
            } else if (m_viewMode == CalendarViewMode::Months) {
                m_viewMode = CalendarViewMode::Days;
                m_pressedSelectorIndex = -1;
                m_focusedSelectorIndex = -1;
                RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
                StartViewFadeAnimation();
                RefreshHoverAtCursor(hwnd);
                Refresh();
            } else {
                Show(false);
            }
            return 0;
        }
        if (m_viewMode == CalendarViewMode::Days) {
            if (wParam == VK_UP) {
                NavigateStep(true);
                RefreshHoverAtCursor(hwnd);
                Refresh();
                return 0;
            }
            if (wParam == VK_DOWN) {
                NavigateStep(false);
                RefreshHoverAtCursor(hwnd);
                Refresh();
                return 0;
            }
            if (wParam == VK_HOME) {
                JumpToToday();
                RefreshHoverAtCursor(hwnd);
                Refresh();
                return 0;
            }
        } else if (m_viewMode == CalendarViewMode::Months || m_viewMode == CalendarViewMode::Years) {
            if (m_focusedSelectorIndex < 0 || m_focusedSelectorIndex >= 12) {
                m_focusedSelectorIndex = (m_viewMode == CalendarViewMode::Months)
                    ? (m_dateService.GetViewMonth() - 1)
                    : std::clamp(m_selectorYear - m_yearPageStart, 0, 11);
            }
            if (wParam == VK_LEFT) {
                if (m_focusedSelectorIndex > 0) m_focusedSelectorIndex--;
                else if (m_viewMode == CalendarViewMode::Years) { NavigateStep(true); m_focusedSelectorIndex = 11; }
                Refresh();
                return 0;
            }
            if (wParam == VK_RIGHT) {
                if (m_focusedSelectorIndex < 11) m_focusedSelectorIndex++;
                else if (m_viewMode == CalendarViewMode::Years) { NavigateStep(false); m_focusedSelectorIndex = 0; }
                Refresh();
                return 0;
            }
            if (wParam == VK_UP) {
                if (m_focusedSelectorIndex >= 4) m_focusedSelectorIndex -= 4;
                else if (m_viewMode == CalendarViewMode::Years) { NavigateStep(true); m_focusedSelectorIndex += 8; }
                else NavigateStep(true);
                Refresh();
                return 0;
            }
            if (wParam == VK_DOWN) {
                if (m_focusedSelectorIndex + 4 < 12) m_focusedSelectorIndex += 4;
                else if (m_viewMode == CalendarViewMode::Years) { NavigateStep(false); m_focusedSelectorIndex -= 8; }
                else NavigateStep(false);
                Refresh();
                return 0;
            }
            if (wParam == VK_RETURN || wParam == VK_SPACE) {
                ConfirmSelectorItem(m_focusedSelectorIndex);
                RefreshHoverAtCursor(hwnd);
                Refresh();
                return 0;
            }
        }
        break;

    case WM_MOUSEWHEEL: {
        if (m_viewMode == CalendarViewMode::Settings) return 0;
        if (GetKeyState(VK_LBUTTON) < 0 || m_pressedSelectorIndex != -1) return 0;
        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
        ScreenToClient(hwnd, &pt);

        const auto& m = m_renderer.GetMetrics();
        bool overCalendarArea = false;
        if (m_viewMode == CalendarViewMode::Days) {
            overCalendarArea = (PtInRect(&m.gridRect, pt) != FALSE) || (PtInRect(&m.weekdaysRect, pt) != FALSE);
        } else {
            overCalendarArea = (PtInRect(&m.selectorGridRect, pt) != FALSE);
        }
        if (!overCalendarArea) return 0;

        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        if (delta == 0) return 0;

        ULONGLONG now = GetTickCount64();
        if ((delta > 0 && m_wheelDeltaAccumulator < 0) ||
            (delta < 0 && m_wheelDeltaAccumulator > 0) ||
            (now - m_lastWheelTime > 300)) {
            m_wheelDeltaAccumulator = 0;
        }
        m_lastWheelTime = now;
        m_wheelDeltaAccumulator += delta;

        if (std::abs(m_wheelDeltaAccumulator) >= WHEEL_DELTA) {
            const bool isTouchpad = (std::abs(delta) < WHEEL_DELTA);
            if (isTouchpad && (now - m_lastTouchpadNavTime < 220)) {
                m_wheelDeltaAccumulator = 0;
                return 0;
            }
            bool goPrev = (m_wheelDeltaAccumulator > 0);
            m_wheelDeltaAccumulator = 0;
            if (isTouchpad) m_lastTouchpadNavTime = now;
            NavigateStep(goPrev);
            RefreshHoverAtCursor(hwnd);
            Refresh();
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        m_isPointerInside = true;
        if (!m_isMouseTracking) {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(TRACKMOUSEEVENT);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            if (TrackMouseEvent(&tme)) {
                m_isMouseTracking = true;
            }
        }

        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
        bool cursorMoved = (std::abs(pt.x - m_cursorPos.x) >= 3 || std::abs(pt.y - m_cursorPos.y) >= 3);
        m_cursorPos = pt;

        const bool oldPrev = m_hoveredPrev;
        const bool oldNext = m_hoveredNext;
        const bool oldHeader = m_hoveredHeader;
        const bool oldFooter = m_hoveredFooter;
        const bool oldToday = m_hoveredTodayPill;
        const bool oldSettings = m_hoveredSettings;
        const int oldCell = m_hoveredCellIndex;
        const int oldSel = m_hoveredSelectorIndex;
        const SettingsHit oldSetItem = m_hoveredSettingsItem;

        RefreshHoverAtCursor(hwnd);

        const bool targetChanged =
            (m_hoveredPrev != oldPrev || m_hoveredNext != oldNext ||
             m_hoveredHeader != oldHeader || m_hoveredFooter != oldFooter ||
             m_hoveredTodayPill != oldToday || m_hoveredSettings != oldSettings ||
             m_hoveredCellIndex != oldCell || m_hoveredSelectorIndex != oldSel ||
             m_hoveredSettingsItem != oldSetItem);

        if (targetChanged) {
            StartHoverAnimation();
            Refresh();
        } else if (cursorMoved) {
            Refresh();
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        m_isMouseTracking = false;
        m_isPointerInside = false;
        m_hoveredCellIndex = -1;
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredHeader = false;
        m_hoveredFooter = false;
        m_hoveredTodayPill = false;
        m_hoveredSettings = false;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_hoveredSettingsItem = SettingsHit::None;
        Refresh();
        if (m_controllerHwnd) {
            PostMessageW(m_controllerHwnd, Constants::WM_POPUP_POINTER_LEFT, 0, 0);
        }
        return 0;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        if (m_openSource == PopupOpenSource::Hover) {
            m_openSource = PopupOpenSource::Click;
        }
        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };

        // Settings gear button in bottom-right corner
        if (m_renderer.HitTestSettingsButton(pt)) {
            if (m_viewMode == CalendarViewMode::Settings) {
                m_viewMode = CalendarViewMode::Days;
            } else {
                m_viewMode = CalendarViewMode::Settings;
            }
            m_hoveredSettingsItem = SettingsHit::None;
            RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
            StartViewFadeAnimation();
            RefreshHoverAtCursor(hwnd);
            Refresh();
            return 0;
        }

        // Footer Today click
        if (m_renderer.HitTestFooter(pt) ||
            (!IsViewingTodayMonth() && m_viewMode != CalendarViewMode::Settings && m_renderer.HitTestTodayPill(pt))) {
            JumpToToday();
            RefreshHoverAtCursor(hwnd);
            Refresh();
            return 0;
        }

        if (m_viewMode == CalendarViewMode::Settings) {
            if (m_renderer.HitTestHeader(pt)) {
                m_viewMode = CalendarViewMode::Days;
                m_hoveredSettingsItem = SettingsHit::None;
                RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
                StartViewFadeAnimation();
                RefreshHoverAtCursor(hwnd);
                Refresh();
                return 0;
            }
            SettingsHit hit = m_renderer.HitTestSettingsItem(pt);
            if (hit != SettingsHit::None) {
                HandleSettingsClick(hit);
            }
            return 0;
        }

        if (m_renderer.HitTestPrev(pt)) {
            NavigateStep(true);
            RefreshHoverAtCursor(hwnd);
            Refresh();
            return 0;
        }
        if (m_renderer.HitTestNext(pt)) {
            NavigateStep(false);
            RefreshHoverAtCursor(hwnd);
            Refresh();
            return 0;
        }
        if (m_viewMode != CalendarViewMode::Years && m_renderer.HitTestHeader(pt)) {
            if (m_viewMode == CalendarViewMode::Days) {
                m_selectorYear = m_dateService.GetViewYear();
                m_viewMode = CalendarViewMode::Months;
                m_focusedSelectorIndex = m_dateService.GetViewMonth() - 1;
                RecalculateSizeAndDpi(static_cast<UINT>(m_currentDpi), true);
            } else {
                m_yearPageStart = (m_selectorYear / 12) * 12;
                m_viewMode = CalendarViewMode::Years;
                m_focusedSelectorIndex = std::clamp(m_selectorYear - m_yearPageStart, 0, 11);
            }
            m_pressedSelectorIndex = -1;
            StartViewFadeAnimation();
            RefreshHoverAtCursor(hwnd);
            Refresh();
            return 0;
        }
        if (m_viewMode != CalendarViewMode::Days) {
            int selIdx = m_renderer.HitTestSelectorCell(pt);
            if (selIdx != -1) {
                m_pressedSelectorIndex = selIdx;
                m_focusedSelectorIndex = selIdx;
                Refresh();
                return 0;
            }
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if ((m_viewMode == CalendarViewMode::Months || m_viewMode == CalendarViewMode::Years) &&
            m_pressedSelectorIndex != -1) {
            POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
            int selIdx = m_renderer.HitTestSelectorCell(pt);
            int pressed = m_pressedSelectorIndex;
            m_pressedSelectorIndex = -1;
            if (selIdx == pressed) {
                ConfirmSelectorItem(selIdx);
                RefreshHoverAtCursor(hwnd);
            }
            Refresh();
            return 0;
        }
        return 0;
    }

    case WM_SETCURSOR: {
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            bool hand = m_renderer.HitTestSettingsButton(pt) ||
                        m_renderer.HitTestFooter(pt) ||
                        (!IsViewingTodayMonth() && m_viewMode != CalendarViewMode::Settings && m_renderer.HitTestTodayPill(pt));
            if (m_viewMode == CalendarViewMode::Settings) {
                hand = hand || m_renderer.HitTestHeader(pt) || (m_renderer.HitTestSettingsItem(pt) != SettingsHit::None);
            } else {
                hand = hand || m_renderer.HitTestPrev(pt) || m_renderer.HitTestNext(pt) ||
                       (m_viewMode != CalendarViewMode::Years && m_renderer.HitTestHeader(pt)) ||
                       (m_viewMode != CalendarViewMode::Days && m_renderer.HitTestSelectorCell(pt) != -1);
            }
            if (hand) {
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32649)));
                return TRUE;
            }
        }
        break;
    }

    case WM_PAINT:
        OnPaint(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_DPICHANGED: {
        m_currentDpi = HIWORD(wParam);
        auto prc = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
        m_renderer.UpdateDpi(m_currentDpi, prc->right - prc->left, prc->bottom - prc->top, ComputeActiveHolidayRows());
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void CalendarWindow::OnPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rcClient{};
    GetClientRect(hwnd, &rcClient);

    RenderState state = BuildRenderState();
    m_renderer.Render(hdc, rcClient, m_dateService, m_holidayService, m_themeManager.GetColors(), state);

    EndPaint(hwnd, &ps);
}

} // namespace CalendarFlyout

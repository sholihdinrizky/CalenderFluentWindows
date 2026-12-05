#include "CalendarWindow.h"
#include "Constants.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>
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

namespace CalendarFlyout {

namespace {
    constexpr const wchar_t* POPUP_CLASS_NAME = L"CalendarFlyout_PopupWindow";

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
}

CalendarWindow::CalendarWindow(HINSTANCE hInstance)
    : m_hInstance(hInstance) {
}

CalendarWindow::~CalendarWindow() {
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
    wc.hbrBackground = nullptr; // Handled in double-buffered WM_PAINT
    wc.lpszClassName = POPUP_CLASS_NAME;

    RegisterClassExW(&wc);

    m_currentDpi = GetWindowDpi(nullptr);
    int width = MulDiv(340, m_currentDpi, 96);
    m_renderer.UpdateDpi(m_currentDpi, width, 0);
    int height = m_renderer.GetMetrics().computedHeight;

    // WS_EX_TOOLWINDOW prevents showing up in the taskbar and Alt+Tab
    // WS_EX_TOPMOST keeps it on top of other desktop windows when active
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
    m_renderer.UpdateDpi(m_currentDpi, width, height);

    return true;
}

void CalendarWindow::UpdateDwmAttributes() {
    if (!m_hwnd) return;

    // 1. Windows 11 rounded corners
    DWORD cornerPref = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    // 2. Immersive dark mode attribute
    BOOL isDark = m_themeManager.IsDarkMode() ? TRUE : FALSE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &isDark, sizeof(isDark));
}

void CalendarWindow::RecalculateSizeAndDpi(UINT targetDpi) {
    m_currentDpi = (targetDpi > 0) ? static_cast<int>(targetDpi) : static_cast<int>(GetWindowDpi(m_hwnd));
    int width = MulDiv(340, m_currentDpi, 96);
    m_renderer.UpdateDpi(m_currentDpi, width, 0);
    int height = m_renderer.GetMetrics().computedHeight;
    SetWindowPos(m_hwnd, nullptr, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void CalendarWindow::PositionNearTray(const RECT* trayIconRect, POINT fallbackPt) {
    // 1. Determine anchor rectangle and target monitor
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

    // 2. Query monitor DPI before sizing the window
    UINT monDpi = 0;
    HMODULE hShcore = GetModuleHandleW(L"shcore.dll");
    if (!hShcore) hShcore = LoadLibraryW(L"shcore.dll");
    if (hShcore && hMon) {
        using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
        auto pfn = reinterpret_cast<GetDpiForMonitorFn>(reinterpret_cast<void*>(GetProcAddress(hShcore, "GetDpiForMonitor")));
        UINT dpiX = 0, dpiY = 0;
        if (pfn && SUCCEEDED(pfn(hMon, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY)) && dpiX > 0) {
            monDpi = dpiX;
        }
    }
    RecalculateSizeAndDpi(monDpi);

    RECT rcWin{};
    GetWindowRect(m_hwnd, &rcWin);
    int winW = rcWin.right - rcWin.left;
    int winH = rcWin.bottom - rcWin.top;

    MONITORINFO mi{};
    mi.cbSize = sizeof(MONITORINFO);
    GetMonitorInfoW(hMon, &mi);
    const RECT& rcWork = mi.rcWork;
    const RECT& rcMon = mi.rcMonitor;

    // 3. Determine taskbar edge on the target monitor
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
        // Open downward below the top taskbar
        posY = hasAnchor ? std::max<int>(rcWork.top + gap, anchorRect->bottom + gap)
                         : (rcWork.top + gap);
        posX = hasAnchor ? ((anchorRect->left + anchorRect->right) / 2 - winW / 2)
                         : (rcWork.right - winW - gap);
        break;

    case ABE_LEFT:
        // Place to the right of the left taskbar, opening downward from the tray anchor
        posX = hasAnchor ? std::max<int>(rcWork.left + gap, anchorRect->right + gap)
                         : (rcWork.left + gap);
        posY = hasAnchor ? anchorRect->top
                         : (rcWork.bottom - winH - gap);
        break;

    case ABE_RIGHT:
        // Place to the left of the right taskbar, opening downward from the tray anchor
        posX = hasAnchor ? std::min<int>(rcWork.right - winW - gap, anchorRect->left - winW - gap)
                         : (rcWork.right - winW - gap);
        posY = hasAnchor ? anchorRect->top
                         : (rcWork.bottom - winH - gap);
        break;

    case ABE_BOTTOM:
    default:
        // Preserve bottom taskbar behavior: anchor above the taskbar / tray icon
        posY = hasAnchor ? std::min<int>(rcWork.bottom - winH - gap, anchorRect->top - winH - gap)
                         : (rcWork.bottom - winH - gap);
        posX = hasAnchor ? ((anchorRect->left + anchorRect->right) / 2 - winW / 2)
                         : (rcWork.right - winW - gap);
        break;
    }

    // Clamp strictly within the monitor's usable work area
    if (posX + winW > rcWork.right - margin) posX = rcWork.right - winW - margin;
    if (posX < rcWork.left + margin) posX = rcWork.left + margin;
    if (posY + winH > rcWork.bottom - margin) posY = rcWork.bottom - winH - margin;
    if (posY < rcWork.top + margin) posY = rcWork.top + margin;

    return POINT{posX, posY};
}

void CalendarWindow::Show(bool show, PopupOpenSource source, const RECT* trayIconRect) {
    if (show) {
        if (IsVisible()) {
            // If already visible, only upgrade hover-open to click-open.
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
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = -1;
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

        // Paint the full calendar content before making the window visible.
        // This avoids the "thin outline / blank popup" symptom: the user sees
        // a fully rendered calendar immediately instead of an empty shell.
        InvalidateRect(m_hwnd, nullptr, FALSE);
        ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
        UpdateWindow(m_hwnd); // Synchronously dispatch WM_PAINT now.
        SetForegroundWindow(m_hwnd);
        SetFocus(m_hwnd);
    } else {
        if (!IsVisible()) return;
        m_viewMode = CalendarViewMode::Days;
        m_hoveredCellIndex = -1;
        m_hoveredPrev = false;
        m_hoveredNext = false;
        m_hoveredHeader = false;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = -1;
        m_wheelDeltaAccumulator = 0;
        m_isMouseTracking = false;
        m_isPointerInside = false;
        m_openSource = PopupOpenSource::None;
        // Hide immediately. Responsiveness is more important than a close animation,
        // and AnimateWindow can block the message pump on some popup/DWM configurations.
        ShowWindow(m_hwnd, SW_HIDE);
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
    Refresh();
}

void CalendarWindow::CaptureToFile(const std::wstring& outPath) {
    if (!m_hwnd) return;

    RECT rc;
    GetClientRect(m_hwnd, &rc);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;

    HDC hdcScreen = GetDC(m_hwnd);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    HBITMAP hBitmap = CreateCompatibleBitmap(hdcScreen, width, height);
    HGDIOBJ oldBm = SelectObject(hdcMem, hBitmap);

    // Render directly into memory DC
    m_renderer.Render(
        hdcMem,
        rc,
        m_dateService,
        m_themeManager.GetColors(),
        m_hoveredCellIndex,
        m_hoveredPrev,
        m_hoveredNext
    );

    // Save as 24-bit uncompressed BMP file
    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = width;
    bih.biHeight = height; // bottom-up
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;

    int rowStride = ((width * 3 + 3) / 4) * 4;
    DWORD imageSize = rowStride * height;
    bih.biSizeImage = imageSize;

    std::vector<BYTE> pixels(imageSize, 0);
    GetDIBits(hdcMem, hBitmap, 0, height, pixels.data(), reinterpret_cast<BITMAPINFO*>(&bih), DIB_RGB_COLORS);

    BITMAPFILEHEADER bfh{};
    bfh.bfType = 0x4D42; // "BM"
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
    } else if (m_viewMode == CalendarViewMode::Months) {
        if (previous) {
            if (m_selectorYear > 1900) m_selectorYear--;
        } else {
            if (m_selectorYear < 2100) m_selectorYear++;
        }
    } else {
        if (previous) {
            if (m_yearPageStart - 12 >= 1900) m_yearPageStart -= 12;
        } else {
            if (m_yearPageStart + 12 <= 2100) m_yearPageStart += 12;
        }
    }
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
    } else if (m_viewMode == CalendarViewMode::Years) {
        m_selectorYear = m_yearPageStart + index;
        m_viewMode = CalendarViewMode::Months;
        m_hoveredSelectorIndex = -1;
        m_pressedSelectorIndex = -1;
        m_focusedSelectorIndex = m_dateService.GetViewMonth() - 1;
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
        m_hoveredPrev = false;
        m_hoveredNext = false;
        return;
    }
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

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            if (m_viewMode == CalendarViewMode::Years) {
                m_viewMode = CalendarViewMode::Months;
                m_pressedSelectorIndex = -1;
                m_focusedSelectorIndex = m_dateService.GetViewMonth() - 1;
                RefreshHoverAtCursor(hwnd);
                Refresh();
            } else if (m_viewMode == CalendarViewMode::Months) {
                m_viewMode = CalendarViewMode::Days;
                m_pressedSelectorIndex = -1;
                m_focusedSelectorIndex = -1;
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
        } else {
            if (m_focusedSelectorIndex < 0 || m_focusedSelectorIndex >= 12) {
                m_focusedSelectorIndex = (m_viewMode == CalendarViewMode::Months)
                    ? (m_dateService.GetViewMonth() - 1)
                    : std::clamp(m_selectorYear - m_yearPageStart, 0, 11);
            }
            if (wParam == VK_LEFT) {
                if (m_focusedSelectorIndex > 0) {
                    m_focusedSelectorIndex--;
                } else if (m_viewMode == CalendarViewMode::Years) {
                    NavigateStep(true);
                    m_focusedSelectorIndex = 11;
                }
                Refresh();
                return 0;
            }
            if (wParam == VK_RIGHT) {
                if (m_focusedSelectorIndex < 11) {
                    m_focusedSelectorIndex++;
                } else if (m_viewMode == CalendarViewMode::Years) {
                    NavigateStep(false);
                    m_focusedSelectorIndex = 0;
                }
                Refresh();
                return 0;
            }
            if (wParam == VK_UP) {
                if (m_focusedSelectorIndex >= 4) {
                    m_focusedSelectorIndex -= 4;
                } else if (m_viewMode == CalendarViewMode::Years) {
                    NavigateStep(true);
                    m_focusedSelectorIndex += 8;
                } else {
                    NavigateStep(true);
                }
                Refresh();
                return 0;
            }
            if (wParam == VK_DOWN) {
                if (m_focusedSelectorIndex + 4 < 12) {
                    m_focusedSelectorIndex += 4;
                } else if (m_viewMode == CalendarViewMode::Years) {
                    NavigateStep(false);
                    m_focusedSelectorIndex -= 8;
                } else {
                    NavigateStep(false);
                }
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
        // Avoid triggering navigation while a button/cell is being pressed
        if (GetKeyState(VK_LBUTTON) < 0 || m_pressedSelectorIndex != -1) {
            return 0;
        }
        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
        ScreenToClient(hwnd, &pt);

        const auto& m = m_renderer.GetMetrics();
        bool overCalendarArea = false;
        if (m_viewMode == CalendarViewMode::Days) {
            overCalendarArea = (PtInRect(&m.gridRect, pt) != FALSE) || (PtInRect(&m.weekdaysRect, pt) != FALSE);
        } else {
            overCalendarArea = (PtInRect(&m.selectorGridRect, pt) != FALSE);
        }
        if (!overCalendarArea) {
            return 0;
        }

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
            if (isTouchpad) {
                m_lastTouchpadNavTime = now;
            }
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
        bool prevHover = m_renderer.HitTestPrev(pt);
        bool nextHover = m_renderer.HitTestNext(pt);
        bool headerHover = (m_viewMode != CalendarViewMode::Years) && m_renderer.HitTestHeader(pt);
        int cellIndex = (m_viewMode == CalendarViewMode::Days) ? m_renderer.HitTestCell(pt) : -1;
        int selIndex = (m_viewMode != CalendarViewMode::Days) ? m_renderer.HitTestSelectorCell(pt) : -1;

        // Repaint ONLY when the hovered target actually changes
        if (cellIndex != m_hoveredCellIndex ||
            prevHover != m_hoveredPrev ||
            nextHover != m_hoveredNext ||
            headerHover != m_hoveredHeader ||
            selIndex != m_hoveredSelectorIndex) {
            m_hoveredCellIndex = cellIndex;
            m_hoveredPrev = prevHover;
            m_hoveredNext = nextHover;
            m_hoveredHeader = headerHover;
            m_hoveredSelectorIndex = selIndex;
            Refresh();
        }
        return 0;
    }

    case WM_MOUSELEAVE: {
        m_isMouseTracking = false;
        m_isPointerInside = false;
        if (m_hoveredCellIndex != -1 || m_hoveredPrev || m_hoveredNext ||
            m_hoveredHeader || m_hoveredSelectorIndex != -1 || m_pressedSelectorIndex != -1) {
            m_hoveredCellIndex = -1;
            m_hoveredPrev = false;
            m_hoveredNext = false;
            m_hoveredHeader = false;
            m_hoveredSelectorIndex = -1;
            m_pressedSelectorIndex = -1;
            Refresh();
        }
        // Notify the controller so hover-opened popups can dismiss when the
        // pointer leaves both the popup and the tray icon.
        if (m_controllerHwnd) {
            PostMessageW(m_controllerHwnd, Constants::WM_POPUP_POINTER_LEFT, 0, 0);
        }
        return 0;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        // Clicking inside a hover-opened popup should make it behave like a
        // click-opened popup: it stays open until explicit dismissal.
        if (m_openSource == PopupOpenSource::Hover) {
            m_openSource = PopupOpenSource::Click;
        }
        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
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
            } else {
                m_yearPageStart = (m_selectorYear / 12) * 12;
                m_viewMode = CalendarViewMode::Years;
                m_focusedSelectorIndex = std::clamp(m_selectorYear - m_yearPageStart, 0, 11);
            }
            m_pressedSelectorIndex = -1;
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
        if (m_viewMode != CalendarViewMode::Days && m_pressedSelectorIndex != -1) {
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
            bool hand = m_renderer.HitTestPrev(pt) ||
                        m_renderer.HitTestNext(pt) ||
                        (m_viewMode != CalendarViewMode::Years && m_renderer.HitTestHeader(pt)) ||
                        (m_viewMode != CalendarViewMode::Days && m_renderer.HitTestSelectorCell(pt) != -1);
            if (hand) {
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32649))); // IDC_HAND
                return TRUE;
            }
        }
        break;
    }

    case WM_PAINT:
        OnPaint(hwnd);
        return 0;

    case WM_ERASEBKGND:
        // Handled completely by double-buffered WM_PAINT to prevent flicker
        return 1;

    case WM_DPICHANGED: {
        m_currentDpi = HIWORD(wParam);
        auto prc = reinterpret_cast<RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top, SWP_NOZORDER | SWP_NOACTIVATE);
        m_renderer.UpdateDpi(m_currentDpi, prc->right - prc->left, prc->bottom - prc->top);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void CalendarWindow::OnPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT rcClient;
    GetClientRect(hwnd, &rcClient);

    m_renderer.Render(
        hdc,
        rcClient,
        m_dateService,
        m_themeManager.GetColors(),
        m_hoveredCellIndex,
        m_hoveredPrev,
        m_hoveredNext,
        m_viewMode,
        m_selectorYear,
        m_yearPageStart,
        m_hoveredHeader,
        m_hoveredSelectorIndex,
        m_pressedSelectorIndex,
        m_focusedSelectorIndex
    );

    EndPaint(hwnd, &ps);
}

} // namespace CalendarFlyout

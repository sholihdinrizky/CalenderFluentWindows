#include <windows.h>
#include <objbase.h>
#include "Application.h"
#include "SingleInstance.h"

int WINAPI wWinMain(
    HINSTANCE hInstance,
    HINSTANCE /*hPrevInstance*/,
    PWSTR /*lpCmdLine*/,
    int /*nCmdShow*/
) {
    // Restrict dynamic DLL loading strictly to System32 to prevent DLL sideloading
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    // Enable Per-Monitor DPI v2 before any window or GDI/DWrite call so Windows
    // never bitmap-stretches the flyout on 125%/150%/200% displays.
    if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
        using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto pSetCtx = reinterpret_cast<SetDpiCtxFn>(
            reinterpret_cast<void*>(GetProcAddress(hUser, "SetProcessDpiAwarenessContext"))
        );
        if (pSetCtx) {
            pSetCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }

    // 0. Ensure attachment to the user's interactive desktop if running in an isolated sub-desktop
    HDESK hDesk = OpenDesktopW(L"default", 0, FALSE, GENERIC_ALL);
    if (hDesk != nullptr) {
        SetThreadDesktop(hDesk);
        CloseDesktop(hDesk);
    }

    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // 1. Single-instance protection
    CalendarFlyout::SingleInstance singleInstance;
    if (!singleInstance.IsUniqueInstance()) {
        if (SUCCEEDED(hrCom)) CoUninitialize();
        return 0;
    }

    // 2. Initialize application controller
    int exitCode = 1;
    {
        CalendarFlyout::Application app(hInstance);
        if (app.Initialize()) {
            exitCode = app.Run();
        }
    }

    if (SUCCEEDED(hrCom)) CoUninitialize();
    return exitCode;
}

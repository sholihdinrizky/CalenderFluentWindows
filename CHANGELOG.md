# Changelog

All notable changes to **CalendarFlyout** are documented in this file.

## [2.0.0] - 2026-12-24

### Added
- **Native Full HD / HiDPI Sharpness (`PerMonitorV2`)**: Embedded Per-Monitor DPI v2 manifest and API initialization so Windows never bitmap-stretches the flyout on 125%–200% displays.
- **Liquid Glass Fluent Rendering Engine (~3.5 MB RAM)**: Rewrote rendering onto a lightweight CPU Signed-Distance-Field (SDF) smoothstep anti-aliased canvas + CPU DirectWrite (`NATURAL_SYMMETRIC` grayscale AA) composited over an ultra-clear real-time **Liquid Glass** blur backdrop with diagonal top specular sheen and double-bevel refractive rim.
- **Locked 60fps Micro-Animations (0% Idle CPU)**: High-precision `QueryPerformanceCounter` + on-demand `1ms` timer resolution during transitions (entrance fade/slide, month slide, view fade, hover spotlight), automatically releasing pixel buffers and timer resolution when idle.
- **Indonesian Calendar & Holiday Legend (SKB 3 Menteri)**: Built-in national holidays (red dot) and collective leave / cuti bersama (amber dot) with automatic grouped holiday descriptions below the grid and dynamic flyout height.
- **Up/Down Navigation Arrows & In-Flyout Settings**: Replaced left/right arrows with vertical Up (`^`) / Down (`v`) chevrons, added a bottom-right **Settings (`⚙`)** button (Language: Indonesia/English, Show on hover, Run at startup, Exit), and streamlined the taskbar right-click menu to **Show on hover** and **Run at startup**.
- **Executable Version Metadata**: Updated `VS_VERSION_INFO` to `2.0.0.0`.

### Preserved
- Native C++20 / Win32 architecture with zero external runtime DLL dependencies.
- All v1.1.0 functionality: adaptive taskbar positioning, per-monitor DPI, mouse wheel/touchpad & keyboard navigation, Show on hover, and Run at startup.

## [1.1.0] - 2026-12-05

### Added
- **Adaptive Taskbar Positioning**: Automatically adapts flyout placement for bottom, top, left, and right Windows taskbar positions using actual taskbar and tray icon geometry, monitor work area, and per-monitor DPI scaling.
- **Mouse Wheel & Touchpad Navigation**: Scroll up/down over the calendar area to navigate to the previous/next month, with precision touchpad two-finger scroll accumulation and gesture debouncing.
- **Keyboard Navigation**: Use `Up Arrow` / `Down Arrow` to switch between months when the calendar window has focus, and full arrow/Enter/Space/Escape navigation in the Month & Year selector.
- **Interactive Month & Year Selector**: Click the Month/Year header to open a compact Fluent-styled 4×3 Month grid (`Jan`–`Dec`) and clickable Year grid (`12` years per page) with hover, pressed, selected, and keyboard-focused states in both light and dark themes.
- **Executable Version Metadata**: Added `VS_VERSION_INFO` (`1.1.0.0`) to Windows resources.

### Preserved
- Native C++20 / Win32 / GDI / DWM architecture with zero external runtime dependencies.
- All existing tray icon interactions (left-click, right-click context menu, Show on hover, Run at startup, persistent settings) and calendar dismissal behavior (`ESC` and click-outside).

## [1.0.0] - 2026-11-27

### Added
- Initial public release of CalendarFlyout.
- Native Windows 11 Fluent-inspired calendar flyout with light/dark theme and accent color support.
- System tray icon with theme adaptation, hover-open, left-click toggle, and right-click context menu (`Open Calendar`, `Show on hover`, `Run at startup`, `Exit`).

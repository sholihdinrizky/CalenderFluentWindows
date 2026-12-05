# Changelog

All notable changes to **CalendarFlyout** are documented in this file.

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

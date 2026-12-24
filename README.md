# CalendarFlyout

**A lightweight, Liquid Glass calendar flyout for Windows 11.**

> ### ✨ What's New in v2.0.0 (Liquid Glass Edition)
> - **Liquid Glass Design (Dark & Light Mode):** Ultra-clear translucent glass backdrop inspired by modern Liquid Glass with diagonal specular sheen and double-bevel refractive rim.
> - **Native Full HD / HiDPI Sharpness (`PerMonitorV2`):** Zero bitmap stretching on 125%–200% displays with smoothstep SDF anti-aliasing and DirectWrite grayscale text rendering.
> - **Ultra-Lightweight (~3.5 MB Active / < 1 MB Idle RAM):** Pure native C++20 engine with locked **60fps** on-demand animations and **0% idle CPU**, packaged as a single standalone `.exe`.
> - **Indonesian Holidays & Collective Leave (SKB 3 Menteri):** Red dots for national holidays, amber dots for *cuti bersama*, plus grouped holiday descriptions below the calendar grid.
> - **Up/Down Navigation & In-Flyout Settings (`⚙`):** Vertical `^` `v` month/year arrows, clickable footer + contextual **Today** pill, built-in Settings panel (Indonesia/English, Show on hover, Run at startup, Exit), and a clean taskbar right-click menu.
> - **Security Hardened:** `LOAD_LIBRARY_SEARCH_SYSTEM32` DLL-sideloading protection, 100% offline, zero telemetry, zero external DLLs.

<p align="center">
  <img src="docs/images/calendar_tray_light.jpg" alt="CalendarFlyout v2.0.0 Light Liquid Glass" width="48%">
  <img src="docs/images/calendar_tray_dark.jpg" alt="CalendarFlyout v2.0.0 Dark Liquid Glass" width="48%">
</p>

---

## Table of Contents

- [🇮🇩 Bahasa Indonesia](#-bahasa-indonesia)
  - [Tentang CalendarFlyout](#tentang-calendarflyout)
  - [Fitur Utama](#fitur-utama)
  - [Cara Menggunakan](#cara-menggunakan)
  - [Pengaturan](#pengaturan)
  - [FAQ](#faq)
- [🇬🇧 English](#-english)
  - [About CalendarFlyout](#about-calendarflyout)
  - [Features](#features)
  - [How to Use](#how-to-use)
  - [Settings](#settings)
  - [FAQ](#faq-1)
- [Changelog](CHANGELOG.md)
- [License](#license)

---

# 🇮🇩 Bahasa Indonesia

## Tentang CalendarFlyout

CalendarFlyout adalah aplikasi kalender native Windows 11 bergaya **Liquid Glass** yang bisa dibuka langsung dari ikon di dekat jam taskbar — cukup **arahkan kursor (hover)** atau klik sekali.

Dirancang super ringan (**~3,5 MB RAM aktif**, **< 1 MB saat idle**, **0% CPU**), tajam di layar Full HD/HiDPI, 100% offline, dan tanpa instalasi rumit.

## Fitur Utama

| Fitur | Manfaat |
|---|---|
| **Desain Liquid Glass (Terang & Gelap)** | Efek kaca transparan bening dengan *specular sheen* & *refractive rim*, otomatis mengikuti tema & warna aksen Windows 11. |
| **Kalender Libur Indonesia (SKB 3 Menteri)** | Penanda **dot merah** untuk hari libur nasional, **dot kuning** untuk cuti bersama, serta daftar keterangan perayaan rapi di bawah kalender. |
| **Hover-to-Glance** | Arahkan kursor ke ikon tray untuk melihat kalender secara instan tanpa klik berulang-ulang. |
| **Navigasi Halus 60fps** | Berpindah bulan/tahun menggunakan tombol panah Atas/Bawah (`^` `v`), scroll mouse/touchpad, atau tombol panah keyboard. |
| **Pemilih Bulan & Tahun + Lompat Hari Ini** | Klik judul bulan/tahun untuk lompat cepat ke bulan/tahun tertentu, atau klik tanggal di footer / tombol **Hari ini** untuk langsung kembali. |
| **Panel Pengaturan di Dalam Flyout (`⚙`)** | Atur bahasa (**Indonesia / English**), **Buka saat kursor diarahkan**, **Jalankan saat Windows mulai**, dan **Keluar** langsung dari ikon gear di pojok kanan bawah. |
| **Posisi Taskbar Adaptif** | Otomatis menyesuaikan posisi taskbar bawah, atas, kiri, maupun kanan serta multi-monitor DPI (`PerMonitorV2`). |

## Cara Menggunakan

1. **Download**: Buka [CalendarFlyout Releases](https://github.com/sholihdinrizky/CalenderFluentWindows/releases), lalu unduh `CalendarFlyout.exe` versi terbaru (`v2.0.0`).
2. **Jalankan**: Klik dua kali `CalendarFlyout.exe` (tidak perlu ekstrak ZIP atau instalasi tambahan).
3. **Buka Kalender**: Klik atau arahkan kursor ke ikon CalendarFlyout di dekat jam taskbar Windows.

## Pengaturan

- **Klik kanan ikon taskbar**: Menu cepat **Show on hover** dan **Run at startup**.
- **Ikon Pengaturan (`⚙`) di pojok kanan bawah kalender**: Pilih bahasa (**Indonesia / English**), aktifkan/nonaktifkan **Buka saat kursor diarahkan**, **Jalankan saat Windows mulai**, atau **Keluar dari CalendarFlyout**.

## FAQ

**Apakah CalendarFlyout gratis dan aman?**  
Ya. Open-source berlisensi MIT, 100% offline, tanpa koneksi internet, tanpa pelacakan, dan hanya memakai DLL bawaan Windows dengan proteksi `LOAD_LIBRARY_SEARCH_SYSTEM32`.

**Seberapa ringan aplikasi ini?**  
Hanya 1 file `.exe` (~1,2 MB) dengan penggunaan RAM sekitar **3,5 MB** saat terbuka dan **< 1 MB** saat idle (0% CPU).

**Bagaimana cara menghapus aplikasi?**  
Buka kalender → klik ikon `⚙` → pilih **Keluar dari CalendarFlyout**, lalu hapus file `CalendarFlyout.exe`.

---

# 🇬🇧 English

## About CalendarFlyout

CalendarFlyout is a native Windows 11 **Liquid Glass** calendar flyout living right next to your taskbar clock — just **hover** or click once to glance at dates without opening a browser or heavy calendar app.

Built in native C++20 for maximum efficiency (**~3.5 MB active RAM**, **< 1 MB idle**, **0% idle CPU**), razor-sharp HiDPI (`PerMonitorV2`) rendering, and zero external dependencies.

## Features

| Feature | Benefit |
|---|---|
| **Liquid Glass UI (Light & Dark)** | Clear translucent glass backdrop with subtle specular sheen and refractive rim, adapting automatically to your Windows 11 theme and accent color. |
| **Indonesian Public Holidays (SKB 3 Menteri)** | Red dots for national holidays, amber dots for collective leave (*cuti bersama*), and grouped holiday descriptions directly below the calendar grid. |
| **Hover-to-Glance** | Automatically preview the calendar simply by hovering over the tray icon. |
| **Smooth 60fps Navigation** | Switch months/years via Up/Down (`^` `v`) chevrons, mouse wheel/touchpad scroll, or keyboard arrow keys. |
| **Interactive Month & Year Picker + Today Jump** | Click the month/year header to jump to any date, and click the footer or **Today** pill to return instantly. |
| **In-Flyout Settings (`⚙`)** | Switch language (**Indonesia / English**), toggle **Show on hover** and **Run at startup**, or exit right from the bottom-right gear button. |
| **Adaptive Taskbar & Per-Monitor DPI** | Automatically aligns to bottom, top, left, and right taskbars across multi-monitor HiDPI setups. |

## How to Use

1. **Download**: Visit [CalendarFlyout Releases](https://github.com/sholihdinrizky/CalenderFluentWindows/releases) and download `CalendarFlyout.exe` (`v2.0.0`).
2. **Run**: Double-click `CalendarFlyout.exe` — no installer or archive extraction required.
3. **Open Calendar**: Click or hover over the CalendarFlyout icon near your Windows taskbar clock.

## Settings

- **Right-click tray icon**: Quick toggles for **Show on hover** and **Run at startup**.
- **Settings icon (`⚙`) in bottom-right corner**: Language (**Indonesia / English**), **Show on hover**, **Run at startup**, and **Exit CalendarFlyout**.

## FAQ

**Is CalendarFlyout free and safe?**  
Yes. It is open-source under the MIT License, works 100% offline with zero telemetry, and is hardened against DLL sideloading (`LOAD_LIBRARY_SEARCH_SYSTEM32`).

**How lightweight is it?**  
A single standalone ~1.2 MB `.exe` using ~3.5 MB RAM while active and < 1 MB idle (0% CPU).

**How do I uninstall it?**  
Open the calendar → click `⚙` → select **Exit CalendarFlyout**, then delete `CalendarFlyout.exe`.

---

## License

Distributed under the [MIT License](LICENSE).

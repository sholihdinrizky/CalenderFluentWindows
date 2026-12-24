#pragma once

namespace CalendarFlyout::L10n {

enum class TextId {
    Today,
    Settings,
    GlassStyle,
    Language,
    ShowOnHover,
    RunAtStartup,
    Exit,
    Crystal,
    Acrylic,
    Mica,
    LangIndonesian,
    LangEnglish
};

inline const wchar_t* Text(bool id, TextId t) {
    switch (t) {
    case TextId::Today:          return id ? L"Hari ini" : L"Today";
    case TextId::Settings:       return id ? L"Pengaturan" : L"Settings";
    case TextId::GlassStyle:     return id ? L"Gaya kaca" : L"Glass style";
    case TextId::Language:       return id ? L"Bahasa" : L"Language";
    case TextId::ShowOnHover:    return id ? L"Buka saat kursor diarahkan" : L"Show on hover";
    case TextId::RunAtStartup:   return id ? L"Jalankan saat Windows mulai" : L"Run at startup";
    case TextId::Exit:           return id ? L"Keluar dari CalendarFlyout" : L"Exit CalendarFlyout";
    case TextId::Crystal:        return L"Crystal";
    case TextId::Acrylic:        return L"Acrylic";
    case TextId::Mica:           return L"Mica";
    case TextId::LangIndonesian: return L"Indonesia";
    case TextId::LangEnglish:    return L"English";
    }
    return L"";
}

inline const wchar_t* MonthName(bool id, int month) {
    static const wchar_t* const kId[12] = {
        L"Januari", L"Februari", L"Maret", L"April", L"Mei", L"Juni",
        L"Juli", L"Agustus", L"September", L"Oktober", L"November", L"Desember"
    };
    static const wchar_t* const kEn[12] = {
        L"January", L"February", L"March", L"April", L"May", L"June",
        L"July", L"August", L"September", L"October", L"November", L"December"
    };
    if (month < 1 || month > 12) return L"";
    return id ? kId[month - 1] : kEn[month - 1];
}

inline const wchar_t* MonthShort(bool id, int month) {
    static const wchar_t* const kId[12] = {
        L"Jan", L"Feb", L"Mar", L"Apr", L"Mei", L"Jun",
        L"Jul", L"Agu", L"Sep", L"Okt", L"Nov", L"Des"
    };
    static const wchar_t* const kEn[12] = {
        L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
        L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec"
    };
    if (month < 1 || month > 12) return L"";
    return id ? kId[month - 1] : kEn[month - 1];
}

inline const wchar_t* WeekdayShort(bool id, int weekday) {
    static const wchar_t* const kId[7] = { L"Min", L"Sen", L"Sel", L"Rab", L"Kam", L"Jum", L"Sab" };
    static const wchar_t* const kEn[7] = { L"Su", L"Mo", L"Tu", L"We", L"Th", L"Fr", L"Sa" };
    if (weekday < 0 || weekday > 6) return L"";
    return id ? kId[weekday] : kEn[weekday];
}

inline const wchar_t* WeekdayFull(bool id, int weekday) {
    static const wchar_t* const kId[7] = { L"Minggu", L"Senin", L"Selasa", L"Rabu", L"Kamis", L"Jumat", L"Sabtu" };
    static const wchar_t* const kEn[7] = { L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday" };
    if (weekday < 0 || weekday > 6) return L"";
    return id ? kId[weekday] : kEn[weekday];
}

} // namespace CalendarFlyout::L10n

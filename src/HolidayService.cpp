#include "HolidayService.h"
#include <algorithm>

namespace CalendarFlyout {

namespace {
    constexpr HolidayKind N = HolidayKind::National;
    constexpr HolidayKind C = HolidayKind::CollectiveLeave;

    struct TableEntry {
        short year;
        unsigned char month;
        unsigned char day;
        HolidayKind kind;
        const wchar_t* nameId;
        const wchar_t* nameEn;
    };

    // Official SKB 3 Menteri (libur nasional + cuti bersama), lunar/religious dates only.
    // Fixed dates (1 Jan, 1 May, 1 Jun, 17 Aug, 25 Dec) and Easter-based dates are computed.
    const TableEntry kTable[] = {
        // ---------------- 2024 ----------------
        {2024, 2, 8,  N, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj"},
        {2024, 2, 10, N, L"Tahun Baru Imlek 2575 Kongzili", L"Chinese New Year"},
        {2024, 3, 11, N, L"Hari Suci Nyepi (Saka 1946)", L"Nyepi (Day of Silence)"},
        {2024, 4, 10, N, L"Hari Raya Idulfitri 1445 H", L"Eid al-Fitr"},
        {2024, 4, 11, N, L"Hari Raya Idulfitri 1445 H", L"Eid al-Fitr"},
        {2024, 5, 23, N, L"Hari Raya Waisak 2568 BE", L"Vesak Day"},
        {2024, 6, 17, N, L"Hari Raya Iduladha 1445 H", L"Eid al-Adha"},
        {2024, 7, 7,  N, L"Tahun Baru Islam 1446 H", L"Islamic New Year"},
        {2024, 9, 16, N, L"Maulid Nabi Muhammad SAW", L"Prophet Muhammad's Birthday"},
        {2024, 2, 9,  C, L"Cuti Bersama Imlek", L"Collective leave (Chinese New Year)"},
        {2024, 3, 12, C, L"Cuti Bersama Nyepi", L"Collective leave (Nyepi)"},
        {2024, 4, 8,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2024, 4, 9,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2024, 4, 12, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2024, 4, 15, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2024, 5, 10, C, L"Cuti Bersama Kenaikan Yesus Kristus", L"Collective leave (Ascension Day)"},
        {2024, 5, 24, C, L"Cuti Bersama Waisak", L"Collective leave (Vesak)"},
        {2024, 6, 18, C, L"Cuti Bersama Iduladha", L"Collective leave (Eid al-Adha)"},
        {2024, 12, 26, C, L"Cuti Bersama Natal", L"Collective leave (Christmas)"},

        // ---------------- 2025 ----------------
        {2025, 1, 27, N, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj"},
        {2025, 1, 29, N, L"Tahun Baru Imlek 2576 Kongzili", L"Chinese New Year"},
        {2025, 3, 29, N, L"Hari Suci Nyepi (Saka 1947)", L"Nyepi (Day of Silence)"},
        {2025, 3, 31, N, L"Hari Raya Idulfitri 1446 H", L"Eid al-Fitr"},
        {2025, 4, 1,  N, L"Hari Raya Idulfitri 1446 H", L"Eid al-Fitr"},
        {2025, 5, 12, N, L"Hari Raya Waisak 2569 BE", L"Vesak Day"},
        {2025, 6, 6,  N, L"Hari Raya Iduladha 1446 H", L"Eid al-Adha"},
        {2025, 6, 27, N, L"Tahun Baru Islam 1447 H", L"Islamic New Year"},
        {2025, 9, 5,  N, L"Maulid Nabi Muhammad SAW", L"Prophet Muhammad's Birthday"},
        {2025, 1, 28, C, L"Cuti Bersama Imlek", L"Collective leave (Chinese New Year)"},
        {2025, 3, 28, C, L"Cuti Bersama Nyepi", L"Collective leave (Nyepi)"},
        {2025, 4, 2,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2025, 4, 3,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2025, 4, 4,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2025, 4, 7,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2025, 5, 13, C, L"Cuti Bersama Waisak", L"Collective leave (Vesak)"},
        {2025, 5, 30, C, L"Cuti Bersama Kenaikan Yesus Kristus", L"Collective leave (Ascension Day)"},
        {2025, 6, 9,  C, L"Cuti Bersama Iduladha", L"Collective leave (Eid al-Adha)"},
        {2025, 12, 26, C, L"Cuti Bersama Natal", L"Collective leave (Christmas)"},

        // ---------------- 2026 ----------------
        {2026, 1, 16, N, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj"},
        {2026, 2, 17, N, L"Tahun Baru Imlek 2577 Kongzili", L"Chinese New Year"},
        {2026, 3, 19, N, L"Hari Suci Nyepi (Saka 1948)", L"Nyepi (Day of Silence)"},
        {2026, 3, 21, N, L"Hari Raya Idulfitri 1447 H", L"Eid al-Fitr"},
        {2026, 3, 22, N, L"Hari Raya Idulfitri 1447 H", L"Eid al-Fitr"},
        {2026, 5, 27, N, L"Hari Raya Iduladha 1447 H", L"Eid al-Adha"},
        {2026, 5, 31, N, L"Hari Raya Waisak 2570 BE", L"Vesak Day"},
        {2026, 6, 16, N, L"Tahun Baru Islam 1448 H", L"Islamic New Year"},
        {2026, 8, 25, N, L"Maulid Nabi Muhammad SAW", L"Prophet Muhammad's Birthday"},
        {2026, 2, 16, C, L"Cuti Bersama Imlek", L"Collective leave (Chinese New Year)"},
        {2026, 3, 18, C, L"Cuti Bersama Nyepi", L"Collective leave (Nyepi)"},
        {2026, 3, 20, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2026, 3, 23, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2026, 3, 24, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2026, 5, 15, C, L"Cuti Bersama Kenaikan Yesus Kristus", L"Collective leave (Ascension Day)"},
        {2026, 5, 28, C, L"Cuti Bersama Iduladha", L"Collective leave (Eid al-Adha)"},
        {2026, 12, 24, C, L"Cuti Bersama Natal", L"Collective leave (Christmas)"},

        // ---------------- 2027 ----------------
        {2027, 1, 5,  N, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj"},
        {2027, 2, 6,  N, L"Tahun Baru Imlek 2578 Kongzili", L"Chinese New Year"},
        {2027, 3, 8,  N, L"Hari Suci Nyepi (Saka 1949)", L"Nyepi (Day of Silence)"},
        {2027, 3, 10, N, L"Hari Raya Idulfitri 1448 H", L"Eid al-Fitr"},
        {2027, 3, 11, N, L"Hari Raya Idulfitri 1448 H", L"Eid al-Fitr"},
        {2027, 5, 17, N, L"Hari Raya Iduladha 1448 H", L"Eid al-Adha"},
        {2027, 5, 20, N, L"Hari Raya Waisak 2571 BE", L"Vesak Day"},
        {2027, 6, 6,  N, L"Tahun Baru Islam 1449 H", L"Islamic New Year"},
        {2027, 8, 15, N, L"Maulid Nabi Muhammad SAW", L"Prophet Muhammad's Birthday"},
        {2027, 12, 26, N, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj"},
        {2027, 2, 5,  C, L"Cuti Bersama Imlek", L"Collective leave (Chinese New Year)"},
        {2027, 3, 9,  C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2027, 3, 12, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2027, 3, 15, C, L"Cuti Bersama Idulfitri", L"Collective leave (Eid al-Fitr)"},
        {2027, 3, 25, C, L"Cuti Bersama Wafat Yesus Kristus", L"Collective leave (Good Friday)"},
        {2027, 5, 18, C, L"Cuti Bersama Iduladha", L"Collective leave (Eid al-Adha)"},
        {2027, 5, 19, C, L"Cuti Bersama Waisak", L"Collective leave (Vesak)"},
        {2027, 12, 24, C, L"Cuti Bersama Natal", L"Collective leave (Christmas)"},
    };

    // Chinese New Year (Imlek) for years without official table data.
    struct MonthDay { short year; unsigned char month; unsigned char day; };
    const MonthDay kImlek[] = {
        {2028, 1, 26}, {2029, 2, 13}, {2030, 2, 3},  {2031, 1, 23}, {2032, 2, 11},
        {2033, 1, 31}, {2034, 2, 19}, {2035, 2, 8},
    };

    long GregorianToJdn(int y, int m, int d) {
        const long a = (14 - m) / 12;
        const long yy = y + 4800 - a;
        const long mm = m + 12 * a - 3;
        return d + (153 * mm + 2) / 5 + 365 * yy + yy / 4 - yy / 100 + yy / 400 - 32045;
    }

    void JdnToGregorian(long jdn, int& y, int& m, int& d) {
        long l = jdn + 68569;
        const long n = 4 * l / 146097;
        l = l - (146097 * n + 3) / 4;
        const long i = 4000 * (l + 1) / 1461001;
        l = l - 1461 * i / 4 + 31;
        const long j = 80 * l / 2447;
        d = static_cast<int>(l - 2447 * j / 80);
        l = j / 11;
        m = static_cast<int>(j + 2 - 12 * l);
        y = static_cast<int>(100 * (n - 49) + i + l);
    }

    long IslamicToJdn(int y, int m, int d) {
        // Tabular (arithmetical) Islamic calendar — an estimate, may differ by +/-1 day.
        return d + static_cast<long>((295 * (m - 1) + 9) / 10) + (y - 1) * 354L + (3 + 11L * y) / 30 + 1948439L;
    }

    void EasterSunday(int y, int& month, int& day) {
        const int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4;
        const int f = (b + 8) / 25, g = (b - f + 1) / 3;
        const int h = (19 * a + b - d - g + 15) % 30;
        const int i = c / 4, k = c % 4;
        const int l = (32 + 2 * e + 2 * i - h - k) % 7;
        const int m = (a + 11 * h + 22 * l) / 451;
        month = (h + l - 7 * m + 114) / 31;
        day = ((h + l - 7 * m + 114) % 31) + 1;
    }
}

std::vector<Holiday> HolidayService::BuildYear(int year) {
    std::vector<Holiday> v;
    auto add = [&](int m, int d, HolidayKind k, std::wstring id, std::wstring en) {
        v.push_back(Holiday{m, d, k, std::move(id), std::move(en)});
    };

    // Fixed national holidays
    add(1, 1, N, L"Tahun Baru " + std::to_wstring(year) + L" Masehi", L"New Year's Day");
    add(5, 1, N, L"Hari Buruh Internasional", L"International Labour Day");
    if (year >= 2017) add(6, 1, N, L"Hari Lahir Pancasila", L"Pancasila Day");
    add(8, 17, N, L"Proklamasi Kemerdekaan RI", L"Independence Day");
    add(12, 25, N, L"Kelahiran Yesus Kristus (Natal)", L"Christmas Day");

    // Easter-based holidays
    int em = 0, ed = 0;
    EasterSunday(year, em, ed);
    const long easter = GregorianToJdn(year, em, ed);
    int y = 0, m = 0, d = 0;
    JdnToGregorian(easter - 2, y, m, d);
    add(m, d, N, L"Wafat Yesus Kristus", L"Good Friday");
    if (year >= 2024) add(em, ed, N, L"Kebangkitan Yesus Kristus (Paskah)", L"Easter Sunday");
    JdnToGregorian(easter + 39, y, m, d);
    add(m, d, N, L"Kenaikan Yesus Kristus", L"Ascension Day");

    bool hasTable = false;
    for (const auto& e : kTable) {
        if (e.year == year) {
            hasTable = true;
            add(e.month, e.day, e.kind, e.nameId, e.nameEn);
        }
    }

    if (!hasTable) {
        // Estimated Islamic holidays (tabular Hijri calendar)
        struct IslamicDef { int m; int d; const wchar_t* id; const wchar_t* en; bool withYear; };
        const IslamicDef defs[] = {
            {7, 27, L"Isra Mikraj Nabi Muhammad SAW", L"Isra Mi'raj", false},
            {10, 1, L"Hari Raya Idulfitri", L"Eid al-Fitr", true},
            {10, 2, L"Hari Raya Idulfitri", L"Eid al-Fitr", true},
            {12, 10, L"Hari Raya Iduladha", L"Eid al-Adha", true},
            {1, 1, L"Tahun Baru Islam", L"Islamic New Year", true},
            {3, 12, L"Maulid Nabi Muhammad SAW", L"Prophet Muhammad's Birthday", false},
        };
        const int approx = static_cast<int>((year - 622) * 33 / 32);
        for (int iy = approx - 1; iy <= approx + 2; ++iy) {
            for (const auto& def : defs) {
                JdnToGregorian(IslamicToJdn(iy, def.m, def.d), y, m, d);
                if (y != year) continue;
                std::wstring id = def.id;
                std::wstring en = def.en;
                if (def.withYear) id += L" " + std::to_wstring(iy) + L" H";
                id += L" (perkiraan)";
                en += L" (est.)";
                add(m, d, N, id, en);
            }
        }
        for (const auto& c : kImlek) {
            if (c.year == year) {
                add(c.month, c.day, N, L"Tahun Baru Imlek " + std::to_wstring(year + 551) + L" Kongzili",
                    L"Chinese New Year");
            }
        }
    }

    std::stable_sort(v.begin(), v.end(), [](const Holiday& a, const Holiday& b) {
        if (a.month != b.month) return a.month < b.month;
        if (a.day != b.day) return a.day < b.day;
        return static_cast<int>(a.kind) < static_cast<int>(b.kind);
    });
    return v;
}

const std::vector<Holiday>& HolidayService::GetYear(int year) const {
    auto it = m_cache.find(year);
    if (it != m_cache.end()) return it->second;
    if (m_cache.size() > 8) m_cache.clear();
    return m_cache.emplace(year, BuildYear(year)).first->second;
}

std::vector<Holiday> HolidayService::GetMonth(int year, int month) const {
    std::vector<Holiday> out;
    for (const auto& h : GetYear(year)) {
        if (h.month == month) out.push_back(h);
    }
    return out;
}

HolidayKind HolidayService::GetKind(int year, int month, int day) const {
    HolidayKind result = HolidayKind::None;
    for (const auto& h : GetYear(year)) {
        if (h.month == month && h.day == day) {
            if (h.kind == HolidayKind::National) return HolidayKind::National;
            result = h.kind;
        }
    }
    return result;
}

} // namespace CalendarFlyout

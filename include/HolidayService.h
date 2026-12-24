#pragma once

#include <map>
#include <string>
#include <vector>

namespace CalendarFlyout {

enum class HolidayKind : unsigned char {
    None = 0,
    National = 1,        // Hari libur nasional (red)
    CollectiveLeave = 2  // Cuti bersama (amber)
};

struct Holiday {
    int month{0};
    int day{0};
    HolidayKind kind{HolidayKind::National};
    std::wstring nameId;
    std::wstring nameEn;
};

// Indonesian public holidays (libur nasional) and collective leave (cuti bersama).
// - Fixed-date and Easter-based holidays are computed for every year.
// - Official SKB 3 Menteri data is embedded for 2024-2027.
// - Other years fall back to estimates (tabular Hijri + Chinese New Year table).
class HolidayService {
public:
    std::vector<Holiday> GetMonth(int year, int month) const;
    HolidayKind GetKind(int year, int month, int day) const;

private:
    const std::vector<Holiday>& GetYear(int year) const;
    static std::vector<Holiday> BuildYear(int year);

    mutable std::map<int, std::vector<Holiday>> m_cache;
};

} // namespace CalendarFlyout

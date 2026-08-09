#include "date_utils.hpp"

#include <cassert>
#include <chrono>

namespace {

std::chrono::sys_days Day(int year, unsigned month, unsigned day) {
    return std::chrono::sys_days{
        std::chrono::year{year} /
        std::chrono::month{month} /
        std::chrono::day{day}
    };
}

}  // namespace

int main() {
    const auto birthday = Day(2006, 8, 23);

    // The calendar has exactly 52 cells per age row.
    assert(WholeWeeksBetween(birthday, Day(2026, 8, 9)) == 1038);

    // Notifications follow real seven-day intervals from the birth date.
    assert(ElapsedWeeksBetween(birthday, Day(2026, 8, 9)) == 1041);
    assert(ElapsedWeeksBetween(birthday, Day(2026, 8, 11)) == 1041);
    assert(ElapsedWeeksBetween(birthday, Day(2026, 8, 12)) == 1042);
}

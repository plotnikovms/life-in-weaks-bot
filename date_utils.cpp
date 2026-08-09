#include "date_utils.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <regex>
#include <sstream>

std::optional<std::chrono::sys_days> ParseBirthday(const std::string& text) {
    static const std::regex pattern(R"(^(\d{2})\.(\d{2})\.(\d{4})$)");
    std::smatch match;
    if (!std::regex_match(text, match, pattern)) {
        return std::nullopt;
    }

    const std::chrono::year_month_day date{
        std::chrono::year{std::stoi(match[3].str())},
        std::chrono::month{static_cast<unsigned>(std::stoi(match[2].str()))},
        std::chrono::day{static_cast<unsigned>(std::stoi(match[1].str()))}
    };
    if (!date.ok()) {
        return std::nullopt;
    }

    const std::chrono::sys_days birthday{date};
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );
    return birthday <= today
        ? std::optional<std::chrono::sys_days>{birthday}
        : std::nullopt;
}

std::string DateToIso(std::chrono::sys_days date) {
    const std::chrono::year_month_day ymd{date};
    std::ostringstream output;
    output << std::setfill('0')
           << std::setw(4) << int(ymd.year()) << '-'
           << std::setw(2) << unsigned(ymd.month()) << '-'
           << std::setw(2) << unsigned(ymd.day());
    return output.str();
}

bool IsOlderThan(
    std::chrono::sys_days birthday,
    std::chrono::sys_days today,
    int years
) {
    const std::chrono::year_month_day current{today};
    const auto threshold_year = current.year() - std::chrono::years{years};
    auto threshold = std::chrono::year_month_day{
        threshold_year,
        current.month(),
        current.day()
    };
    if (!threshold.ok()) {
        threshold = std::chrono::year_month_day{
            std::chrono::year_month_day_last{
                threshold_year,
                std::chrono::month_day_last{current.month()}
            }
        };
    }

    return birthday < std::chrono::sys_days{threshold};
}

std::int64_t WholeWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
) {
    if (to <= from) {
        return 0;
    }

    const std::chrono::year_month_day birthday{from};
    const std::chrono::year_month_day current{to};
    int full_years = int(current.year()) - int(birthday.year());

    auto anniversary = std::chrono::year_month_day{
        current.year(),
        birthday.month(),
        birthday.day()
    };
    if (!anniversary.ok()) {
        anniversary = std::chrono::year_month_day{
            std::chrono::year_month_day_last{
                current.year(),
                std::chrono::month_day_last{birthday.month()}
            }
        };
    }
    if (current < anniversary) {
        --full_years;
        const auto anniversary_year = current.year() - std::chrono::years{1};
        anniversary = std::chrono::year_month_day{
            anniversary_year,
            birthday.month(),
            birthday.day()
        };
        if (!anniversary.ok()) {
            anniversary = std::chrono::year_month_day{
                std::chrono::year_month_day_last{
                    anniversary_year,
                    std::chrono::month_day_last{birthday.month()}
                }
            };
        }
    }

    const auto weeks_since_birthday = std::min<std::int64_t>(
        52,
        (to - std::chrono::sys_days{anniversary}).count() / 7
    );
    return static_cast<std::int64_t>(full_years) * 52 +
        weeks_since_birthday;
}

std::int64_t ElapsedWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
) {
    if (to <= from) {
        return 0;
    }

    return (to - from).count() / 7;
}

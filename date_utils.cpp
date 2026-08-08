#include "date_utils.hpp"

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

std::int64_t WholeWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
) {
    if (to <= from) {
        return 0;
    }

    return (to - from).count() / 7;
}

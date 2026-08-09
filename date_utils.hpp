#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

std::optional<std::chrono::sys_days> ParseBirthday(const std::string& text);
std::string DateToIso(std::chrono::sys_days date);
bool IsOlderThan(
    std::chrono::sys_days birthday,
    std::chrono::sys_days today,
    int years
);
std::int64_t WholeWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
);
std::int64_t ElapsedWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
);

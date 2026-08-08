#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

std::optional<std::chrono::sys_days> ParseBirthday(const std::string& text);
std::string DateToIso(std::chrono::sys_days date);
std::int64_t WholeWeeksBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
);

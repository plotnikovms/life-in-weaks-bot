#pragma once

#include <chrono>
#include <optional>
#include <string>

std::optional<std::chrono::sys_days> ParseBirthday(const std::string& text);
std::string DateToIso(std::chrono::sys_days date);

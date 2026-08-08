#pragma once

#include <chrono>
#include <cstdint>

struct User {
    std::int64_t user_id;
    std::chrono::sys_days birthday;
};

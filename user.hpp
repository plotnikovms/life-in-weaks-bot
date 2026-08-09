#pragma once

#include "message_tone.hpp"

#include <chrono>
#include <cstdint>
#include <optional>

struct User {
    std::int64_t user_id;
    std::chrono::sys_days birthday;
    std::optional<std::int64_t> last_notified_week;
    MessageTone message_tone = MessageTone::Calm;
    std::optional<std::int64_t> referred_by;
};

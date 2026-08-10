#pragma once

#include "message_tone.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

struct User {
    std::int64_t user_id;
    std::chrono::sys_days birthday;
    std::optional<std::int64_t> last_notified_week;
    std::optional<std::int64_t> last_notified_elapsed_week;
    MessageTone message_tone = MessageTone::Calm;
    std::optional<std::int64_t> referred_by;
    std::string username;
    std::string first_name;
    std::string last_name;
    std::optional<std::int64_t> created_at;
    std::optional<std::int64_t> last_seen_at;
    bool notifications_enabled = true;
};

#pragma once

#include <tgbot/tgbot.h>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

std::optional<std::string> PrepareShareMessage(
    const TgBot::Bot& bot,
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    const std::string& mini_app_url,
    const std::string& bot_username
);

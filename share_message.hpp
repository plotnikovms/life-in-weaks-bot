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
    std::int64_t storage_chat_id,
    const std::string& bot_username
);

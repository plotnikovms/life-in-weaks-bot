#pragma once

#include <tgbot/tgbot.h>

#include <chrono>
#include <cstdint>
#include <string>

void SendMiniApp(
    TgBot::Bot& bot,
    std::int64_t chat_id,
    const std::string& mini_app_url,
    std::chrono::sys_days birthday,
    const std::string& bot_username,
    const std::string& message
);

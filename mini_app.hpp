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
    std::int64_t share_storage_chat_id,
    const std::string& bot_username,
    const std::string& message,
    bool prepare_share = true
);

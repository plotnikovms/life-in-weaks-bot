#pragma once

#include <cstdint>
#include <string>

struct Config {
    std::string bot_token;
    std::string mini_app_url;
    std::int64_t share_storage_chat_id;
    std::int64_t admin_user_id;
};

Config LoadConfig(const std::string& path);

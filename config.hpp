#pragma once

#include <string>

struct Config {
    std::string bot_token;
    std::string mini_app_url;
};

Config LoadConfig(const std::string& path);

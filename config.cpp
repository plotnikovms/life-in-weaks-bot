#include "config.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace {

std::string Trim(std::string value) {
    const auto is_not_space = [](unsigned char character) {
        return !std::isspace(character);
    };

    const auto start = std::find_if(value.begin(), value.end(), is_not_space);
    const auto end = std::find_if(value.rbegin(), value.rend(), is_not_space)
        .base();
    return start < end ? std::string{start, end} : std::string{};
}

std::string Unquote(std::string value) {
    if (value.size() >= 2 &&
        ((value.front() == '\'' && value.back() == '\'') ||
         (value.front() == '"' && value.back() == '"'))) {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

}  // namespace

Config LoadConfig(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Could not open " + path);
    }

    std::unordered_map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        line = Trim(line);
        if (line.empty() || line.front() == '#') {
            continue;
        }

        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            throw std::runtime_error("Invalid line in " + path);
        }

        const std::string key = Trim(line.substr(0, separator));
        const std::string value = Unquote(Trim(line.substr(separator + 1)));
        if (key.empty()) {
            throw std::runtime_error("Empty key in " + path);
        }
        values[key] = value;
    }

    Config config{
        .bot_token = values["BOT_TOKEN"],
        .mini_app_url = values["MINI_APP_URL"],
        .share_storage_chat_id = 0,
        .admin_user_id = 0
    };
    if (config.bot_token.empty()) {
        throw std::runtime_error("BOT_TOKEN is not set in " + path);
    }
    if (config.mini_app_url.empty()) {
        throw std::runtime_error("MINI_APP_URL is not set in " + path);
    }
    try {
        std::size_t parsed = 0;
        config.share_storage_chat_id = std::stoll(
            values["SHARE_STORAGE_CHAT_ID"],
            &parsed
        );
        if (parsed != values["SHARE_STORAGE_CHAT_ID"].size() ||
            config.share_storage_chat_id >= 0) {
            throw std::invalid_argument{"invalid channel ID"};
        }
    } catch (const std::exception&) {
        throw std::runtime_error(
            "SHARE_STORAGE_CHAT_ID must be a negative channel ID in " + path
        );
    }
    try {
        std::size_t parsed = 0;
        config.admin_user_id = std::stoll(values["ADMIN_USER_ID"], &parsed);
        if (parsed != values["ADMIN_USER_ID"].size() ||
            config.admin_user_id <= 0) {
            throw std::invalid_argument{"invalid user ID"};
        }
    } catch (const std::exception&) {
        throw std::runtime_error(
            "ADMIN_USER_ID must be a positive Telegram user ID in " + path
        );
    }
    return config;
}

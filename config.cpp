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
        .mini_app_url = values["MINI_APP_URL"]
    };
    if (config.bot_token.empty()) {
        throw std::runtime_error("BOT_TOKEN is not set in " + path);
    }
    if (config.mini_app_url.empty()) {
        throw std::runtime_error("MINI_APP_URL is not set in " + path);
    }
    return config;
}

#include "share_message.hpp"

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>

#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int WholeMonthsBetween(
    std::chrono::sys_days from,
    std::chrono::sys_days to
) {
    const std::chrono::year_month_day birthday{from};
    const std::chrono::year_month_day current{to};
    int months =
        (int(current.year()) - int(birthday.year())) * 12 +
        (int(unsigned(current.month())) - int(unsigned(birthday.month())));
    if (current.day() < birthday.day()) {
        --months;
    }
    return std::max(0, months);
}

std::string AgeText(int total_months) {
    const int years = total_months / 12;
    const int months = total_months % 12;
    return "I am " + std::to_string(years) +
        (years == 1 ? " year" : " years") + " and " +
        std::to_string(months) + (months == 1 ? " month" : " months") +
        " old.";
}

std::string AssetUrl(std::string base_url) {
    const auto query = base_url.find('?');
    if (query != std::string::npos) {
        base_url.erase(query);
    }
    if (!base_url.empty() && base_url.back() != '/') {
        base_url.push_back('/');
    }
    return base_url + "share-card.png";
}

std::string BuildResult(
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    const std::string& mini_app_url,
    const std::string& bot_username
) {
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );
    const std::string referral_url =
        "https://t.me/" + bot_username + "?start=share_" +
        std::to_string(user_id);
    const std::string caption =
        AgeText(WholeMonthsBetween(birthday, today)) +
        "\n\nSee what your life looks like: " + referral_url;

    boost::property_tree::ptree result;
    result.put("type", "photo");
    result.put("id", "life-in-weeks");
    result.put("photo_url", AssetUrl(mini_app_url));
    result.put("thumbnail_url", AssetUrl(mini_app_url));
    result.put("caption", caption);

    boost::property_tree::ptree button;
    button.put("text", "Create my calendar");
    button.put("url", referral_url);
    boost::property_tree::ptree row;
    row.push_back({"", button});
    boost::property_tree::ptree keyboard;
    keyboard.push_back({"", row});
    boost::property_tree::ptree markup;
    markup.add_child("inline_keyboard", keyboard);
    result.add_child("reply_markup", markup);

    std::ostringstream output;
    boost::property_tree::write_json(output, result, false);
    return output.str();
}

}  // namespace

std::optional<std::string> PrepareShareMessage(
    const TgBot::Bot& bot,
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    const std::string& mini_app_url,
    const std::string& bot_username
) {
    try {
        const TgBot::Url url{
            "https://api.telegram.org/bot" + bot.getToken() +
            "/savePreparedInlineMessage"
        };
        const std::vector<TgBot::HttpReqArg> arguments{
            {"user_id", user_id},
            {"result", BuildResult(
                user_id,
                birthday,
                mini_app_url,
                bot_username
            )},
            {"allow_user_chats", "true"},
            {"allow_bot_chats", "true"},
            {"allow_group_chats", "true"},
            {"allow_channel_chats", "true"}
        };
        const std::string response = bot.getApi()._httpClient.makeRequest(
            url,
            arguments
        );
        std::istringstream input{response};
        boost::property_tree::ptree json;
        boost::property_tree::read_json(input, json);
        if (!json.get<bool>("ok", false)) {
            std::cerr << "savePreparedInlineMessage failed: " << response << '\n';
            return std::nullopt;
        }
        return json.get<std::string>("result.id");
    } catch (const std::exception& exception) {
        std::cerr
            << "Could not prepare share message: "
            << exception.what()
            << '\n';
        return std::nullopt;
    }
}

#include "mini_app.hpp"

#include "date_utils.hpp"

#include <memory>
#include <string>

namespace {

TgBot::InlineKeyboardMarkup::Ptr MakeMiniAppKeyboard(
    const std::string& mini_app_url,
    std::chrono::sys_days birthday
) {
    auto web_app = std::make_shared<TgBot::WebAppInfo>();
    web_app->url = mini_app_url + "?birthday=" + DateToIso(birthday);

    auto button = std::make_shared<TgBot::InlineKeyboardButton>();
    button->text = "Open life calendar";
    button->webApp = web_app;

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({button});
    return keyboard;
}

}  // namespace

void SendMiniApp(
    TgBot::Bot& bot,
    std::int64_t chat_id,
    const std::string& mini_app_url,
    std::chrono::sys_days birthday
) {
    bot.getApi().sendMessage(
        chat_id,
        "Your life calendar is ready.",
        nullptr,
        nullptr,
        MakeMiniAppKeyboard(mini_app_url, birthday)
    );
}

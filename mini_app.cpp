#include "mini_app.hpp"

#include "date_utils.hpp"
#include "share_message.hpp"

#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

namespace {

TgBot::InlineKeyboardMarkup::Ptr MakeMiniAppKeyboard(
    const std::string& mini_app_url,
    std::chrono::sys_days birthday,
    std::int64_t user_id,
    const std::string& bot_username,
    const std::optional<std::string>& share_message_id
) {
    auto web_app = std::make_shared<TgBot::WebAppInfo>();
    const char separator = mini_app_url.find('?') == std::string::npos
        ? '?'
        : '&';
    web_app->url = mini_app_url + separator + "birthday=" + DateToIso(birthday) +
        "&user_id=" + std::to_string(user_id) + "&bot=" + bot_username;
    if (share_message_id) {
        web_app->url += "&share_id=" + *share_message_id;
    }

    auto button = std::make_shared<TgBot::InlineKeyboardButton>();
    button->text = "Открыть календарь жизни";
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
    std::chrono::sys_days birthday,
    std::int64_t share_storage_chat_id,
    const std::string& bot_username,
    const std::string& message,
    bool prepare_share
) {
    const auto sent_message = bot.getApi().sendMessage(
        chat_id,
        message,
        nullptr,
        nullptr,
        MakeMiniAppKeyboard(
            mini_app_url,
            birthday,
            chat_id,
            bot_username,
            std::nullopt
        )
    );
    if (!prepare_share || !sent_message) {
        return;
    }

    std::thread(
        [token = bot.getToken(), chat_id, birthday, share_storage_chat_id,
         mini_app_url, bot_username, message_id = sent_message->messageId]() {
            try {
                TgBot::BoostHttpOnlySslClient http_client;
                TgBot::Bot background_bot(token, http_client);
                const auto share_message_id = PrepareShareMessage(
                    background_bot,
                    chat_id,
                    birthday,
                    share_storage_chat_id,
                    bot_username
                );
                if (!share_message_id) {
                    return;
                }
                background_bot.getApi().editMessageReplyMarkup(
                    chat_id,
                    message_id,
                    "",
                    MakeMiniAppKeyboard(
                        mini_app_url,
                        birthday,
                        chat_id,
                        bot_username,
                        share_message_id
                    )
                );
            } catch (const std::exception& exception) {
                std::cerr
                    << "Could not attach share action: "
                    << exception.what()
                    << '\n';
            }
        }
    ).detach();
}

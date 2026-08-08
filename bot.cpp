#include "date_utils.hpp"
#include "mini_app.hpp"
#include "repository.hpp"
#include "user.hpp"

#include <tgbot/tgbot.h>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

namespace {

void RegisterHandlers(
    TgBot::Bot& bot,
    Repository& repository,
    const std::string& mini_app_url
) {
    bot.getEvents().onCommand(
        "start",
        [&bot, &repository, mini_app_url](TgBot::Message::Ptr message) {
            const auto user = repository.GetUser(message->chat->id);
            if (user) {
                SendMiniApp(
                    bot,
                    message->chat->id,
                    mini_app_url,
                    user->birthday
                );
                return;
            }

            bot.getApi().sendMessage(
                message->chat->id,
                "Hi! Please enter your birth date in DD.MM.YYYY format."
            );
        }
    );

    bot.getEvents().onAnyMessage(
        [&bot, &repository, mini_app_url](TgBot::Message::Ptr message) {
            if (message->text.empty() || message->text.starts_with('/')) {
                return;
            }

            const std::int64_t user_id = message->chat->id;
            const auto existing_user = repository.GetUser(user_id);
            if (existing_user) {
                SendMiniApp(
                    bot,
                    message->chat->id,
                    mini_app_url,
                    existing_user->birthday
                );
                return;
            }

            const auto birthday = ParseBirthday(message->text);
            if (!birthday) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Invalid date. Please use DD.MM.YYYY."
                );
                return;
            }

            if (!repository.AddUser({user_id, *birthday})) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Could not save your birth date."
                );
                return;
            }

            SendMiniApp(bot, message->chat->id, mini_app_url, *birthday);
        }
    );
}

}  // namespace

int main() {
    const char* token = std::getenv("BOT_TOKEN");
    const char* mini_app_url = std::getenv("MINI_APP_URL");
    if (token == nullptr || *token == '\0') {
        std::cerr << "BOT_TOKEN is not set\n";
        return 1;
    }
    if (mini_app_url == nullptr || *mini_app_url == '\0') {
        std::cerr << "MINI_APP_URL is not set\n";
        return 1;
    }

    try {
        Repository repository("users.db");
        TgBot::Bot bot(token);
        RegisterHandlers(bot, repository, mini_app_url);

        std::cout << "Bot started: @" << bot.getApi().getMe()->username << '\n';
        TgBot::TgLongPoll long_poll(bot);
        while (true) {
            long_poll.start();
        }
    } catch (const std::exception& exception) {
        std::cerr << "Fatal error: " << exception.what() << '\n';
        return 1;
    }
}

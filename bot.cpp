#include <tgbot/tgbot.h>
#include <sqlite3.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <optional>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>

struct User {
    std::int64_t user_id;
    std::chrono::sys_days birthday;
};

class Repository {
  public:
    explicit Repository(const char* db_name) {
        int res = sqlite3_open(db_name, &db_);
        if (res != SQLITE_OK) {
            throw std::runtime_error(
                std::string("sqlite3_open failed: ") + sqlite3_errmsg(db_)
            );
        }

        res = sqlite3_exec(
            db_,
            R"(
                create table if not exists users (
                    user_id integer primary key,
                    birthday integer not null
                );
            )",
            nullptr,
            nullptr,
            nullptr
        );

        if (res != SQLITE_OK) {
            throw std::runtime_error(
                std::string("sqlite3_exec failed: ") + sqlite3_errmsg(db_)
            );
        }

        res = sqlite3_prepare_v2(
            db_,
            "insert into users (user_id, birthday) values (?, ?)",
            -1,
            &stmt_add_,
            nullptr
        );

        if (res != SQLITE_OK) {
            throw std::runtime_error(
                std::string("prepare add failed: ") + sqlite3_errmsg(db_)
            );
        }

        res = sqlite3_prepare_v2(
            db_,
            "select birthday from users where user_id = ?",
            -1,
            &stmt_get_,
            nullptr
        );

        if (res != SQLITE_OK) {
            throw std::runtime_error(
                std::string("prepare get failed: ") + sqlite3_errmsg(db_)
            );
        }
    }

    ~Repository() {
        sqlite3_finalize(stmt_add_);
        sqlite3_finalize(stmt_get_);
        sqlite3_close(db_);
    }

    Repository(const Repository&) = delete;
    Repository& operator=(const Repository&) = delete;

    bool HasUser(std::int64_t user_id) const noexcept {
        return GetUser(user_id).has_value();
    }

    std::optional<User> GetUser(std::int64_t user_id) const noexcept {
        int res = sqlite3_bind_int64(stmt_get_, 1, user_id);
        if (res != SQLITE_OK) {
            std::cerr << "bind get user failed: " << sqlite3_errmsg(db_) << '\n';
            sqlite3_reset(stmt_get_);
            return std::nullopt;
        }

        res = sqlite3_step(stmt_get_);

        std::optional<User> result;

        if (res == SQLITE_ROW) {
            const auto birthday_days = sqlite3_column_int64(stmt_get_, 0);

            result = User{
                .user_id = user_id,
                .birthday = std::chrono::sys_days{
                    std::chrono::days{birthday_days}
                }
            };
        } else if (res != SQLITE_DONE) {
            std::cerr << "get user failed: " << sqlite3_errmsg(db_) << '\n';
        }

        sqlite3_reset(stmt_get_);
        sqlite3_clear_bindings(stmt_get_);

        return result;
    }

    bool AddUser(const User& user) const noexcept {
        int res = sqlite3_bind_int64(
            stmt_add_,
            1,
            user.user_id
        );

        if (res != SQLITE_OK) {
            std::cerr << "bind user_id failed: " << sqlite3_errmsg(db_) << '\n';
            sqlite3_reset(stmt_add_);
            return false;
        }

        res = sqlite3_bind_int64(
            stmt_add_,
            2,
            user.birthday.time_since_epoch().count()
        );

        if (res != SQLITE_OK) {
            std::cerr << "bind birthday failed: " << sqlite3_errmsg(db_) << '\n';
            sqlite3_reset(stmt_add_);
            sqlite3_clear_bindings(stmt_add_);
            return false;
        }

        res = sqlite3_step(stmt_add_);

        bool ok = true;

        if (res != SQLITE_DONE) {
            std::cerr << "add user failed: " << sqlite3_errmsg(db_) << '\n';
            ok = false;
        }

        sqlite3_reset(stmt_add_);
        sqlite3_clear_bindings(stmt_add_);

        return ok;
    }

  private:
    sqlite3* db_ = nullptr;
    sqlite3_stmt* stmt_add_ = nullptr;
    sqlite3_stmt* stmt_get_ = nullptr;
};

std::optional<std::chrono::sys_days> ParseBirthday(const std::string& text) {
    static const std::regex pattern(R"(^(\d{2})\.(\d{2})\.(\d{4})$)");

    std::smatch match;
    if (!std::regex_match(text, match, pattern)) {
        return std::nullopt;
    }

    const int day = std::stoi(match[1].str());
    const int month = std::stoi(match[2].str());
    const int year = std::stoi(match[3].str());

    const std::chrono::year_month_day ymd{
        std::chrono::year{year},
        std::chrono::month{static_cast<unsigned>(month)},
        std::chrono::day{static_cast<unsigned>(day)}
    };

    if (!ymd.ok()) {
        return std::nullopt;
    }

    const std::chrono::sys_days birthday{ymd};
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );

    if (birthday > today) {
        return std::nullopt;
    }

    return birthday;
}

std::string DateToIso(std::chrono::sys_days date) {
    const std::chrono::year_month_day ymd{date};

    std::ostringstream out;
    out << std::setfill('0')
        << std::setw(4) << int(ymd.year()) << '-'
        << std::setw(2) << unsigned(ymd.month()) << '-'
        << std::setw(2) << unsigned(ymd.day());

    return out.str();
}

TgBot::InlineKeyboardMarkup::Ptr MakeMiniAppKeyboard(
    const std::string& base_url,
    std::chrono::sys_days birthday
) {
    auto web_app = std::make_shared<TgBot::WebAppInfo>();
    web_app->url =
        base_url + "?birthday=" + DateToIso(birthday);

    auto button = std::make_shared<TgBot::InlineKeyboardButton>();
    button->text = "Open life calendar";
    button->webApp = web_app;

    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({button});

    return keyboard;
}

void SendMiniApp(
    TgBot::Bot& bot,
    std::int64_t chat_id,
    const std::string& mini_app_url,
    std::chrono::sys_days birthday
) {
    auto keyboard = MakeMiniAppKeyboard(mini_app_url, birthday);

    bot.getApi().sendMessage(
        chat_id,
        "Your life calendar is ready.",
        nullptr,
        nullptr,
        keyboard
    );
}

int main() {
    const char* token_env = std::getenv("BOT_TOKEN");
    const char* mini_app_url_env = std::getenv("MINI_APP_URL");

    if (token_env == nullptr || std::string(token_env).empty()) {
        std::cerr << "BOT_TOKEN environment variable is not set\n";
        return 1;
    }

    if (mini_app_url_env == nullptr || std::string(mini_app_url_env).empty()) {
        std::cerr << "MINI_APP_URL environment variable is not set\n";
        return 1;
    }

    const std::string token = token_env;
    const std::string mini_app_url = mini_app_url_env;

    try {
        Repository repository("users.db");
        TgBot::Bot bot(token);

        bot.getEvents().onCommand(
            "start",
            [&bot, &repository, &mini_app_url](TgBot::Message::Ptr message) {
                const std::int64_t user_id = message->chat->id;

                const auto user = repository.GetUser(user_id);

                if (user.has_value()) {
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
            [&bot, &repository, &mini_app_url](TgBot::Message::Ptr message) {
                if (message->text.empty()) {
                    return;
                }

                if (message->text.starts_with('/')) {
                    return;
                }

                const std::int64_t user_id = message->chat->id;

                const auto existing_user = repository.GetUser(user_id);

                if (existing_user.has_value()) {
                    SendMiniApp(
                        bot,
                        message->chat->id,
                        mini_app_url,
                        existing_user->birthday
                    );
                    return;
                }

                const auto birthday = ParseBirthday(message->text);

                if (!birthday.has_value()) {
                    bot.getApi().sendMessage(
                        message->chat->id,
                        "Invalid date. Please use DD.MM.YYYY."
                    );
                    return;
                }

                const User user{
                    .user_id = user_id,
                    .birthday = *birthday
                };

                if (!repository.AddUser(user)) {
                    bot.getApi().sendMessage(
                        message->chat->id,
                        "Could not save your birth date."
                    );
                    return;
                }

                SendMiniApp(
                    bot,
                    message->chat->id,
                    mini_app_url,
                    *birthday
                );
            }
        );

        std::cout
            << "Bot: "
            << bot.getApi().getMe()->username
            << '\n';

        TgBot::TgLongPoll long_poll(bot);

        while (true) {
            long_poll.start();
        }
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
}

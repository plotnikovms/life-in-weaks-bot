#include "analytics.hpp"

#include "date_utils.hpp"
#include "repository.hpp"

#include <tgbot/tgbot.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <iomanip>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

bool IsAdmin(
    const TgBot::Message::Ptr& message,
    std::int64_t admin_user_id
) {
    return message && message->chat && message->from &&
        message->chat->type == TgBot::Chat::Type::Private &&
        message->chat->id == admin_user_id &&
        message->from->id == admin_user_id;
}

std::string EscapeHtml(const std::string& value) {
    std::string result;
    for (char character : value) {
        switch (character) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            case '"': result += "&quot;"; break;
            default: result += character;
        }
    }
    return result;
}

std::string DisplayName(const User& user) {
    std::string name = user.first_name;
    if (!user.last_name.empty()) {
        if (!name.empty()) {
            name += ' ';
        }
        name += user.last_name;
    }
    if (name.empty()) {
        name = "User " + std::to_string(user.user_id);
    }
    return name;
}

std::string UserLink(const User& user) {
    const std::string url = user.username.empty()
        ? "tg://user?id=" + std::to_string(user.user_id)
        : "https://t.me/" + user.username;
    return "<a href=\"" + url + "\">" +
        EscapeHtml(DisplayName(user)) + "</a>";
}

std::string FormatTime(const std::optional<std::int64_t>& timestamp) {
    if (!timestamp) {
        return "неизвестно";
    }
    const std::time_t value = static_cast<std::time_t>(*timestamp);
    std::tm utc{};
    gmtime_r(&value, &utc);
    std::ostringstream output;
    output << std::put_time(&utc, "%d.%m.%Y %H:%M UTC");
    return output.str();
}

std::string FormatBirthday(std::chrono::sys_days birthday) {
    const std::chrono::year_month_day date{birthday};
    std::ostringstream output;
    output << std::setfill('0')
           << std::setw(2) << unsigned(date.day()) << '.'
           << std::setw(2) << unsigned(date.month()) << '.'
           << int(date.year());
    return output.str();
}

void SendHtml(
    TgBot::Bot& bot,
    std::int64_t chat_id,
    const std::string& text
) {
    bot.getApi().sendMessage(
        chat_id,
        text,
        nullptr,
        nullptr,
        nullptr,
        "HTML"
    );
}

}  // namespace

void RegisterAnalyticsHandlers(
    TgBot::Bot& bot,
    Repository& repository,
    std::int64_t admin_user_id
) {
    bot.getEvents().onCommand(
        "stats",
        [&bot, &repository, admin_user_id](TgBot::Message::Ptr message) {
            if (!IsAdmin(message, admin_user_id)) {
                return;
            }
            const auto users = repository.GetUsers();
            const auto now = std::chrono::system_clock::to_time_t(
                std::chrono::system_clock::now()
            );
            const auto count_since = [&users, now](
                std::int64_t seconds,
                bool created
            ) {
                return std::count_if(users.begin(), users.end(), [&](const User& user) {
                    const auto& value = created ? user.created_at : user.last_seen_at;
                    return value && *value >= now - seconds;
                });
            };

            std::map<MessageTone, int> tones;
            int referrals = 0;
            for (const auto& user : users) {
                ++tones[user.message_tone];
                referrals += user.referred_by.has_value();
            }

            std::ostringstream text;
            text << "<b>Аналитика</b>\n\n"
                 << "Пользователей: <b>" << users.size() << "</b>\n"
                 << "Новых за сутки: " << count_since(86400, true) << "\n"
                 << "Новых за 7 дней: " << count_since(604800, true) << "\n"
                 << "Новых за 30 дней: " << count_since(2592000, true) << "\n\n"
                 << "Активны за 7 дней: " << count_since(604800, false) << "\n"
                 << "Активны за 30 дней: " << count_since(2592000, false) << "\n"
                 << "Пришли по приглашениям: " << referrals << "\n\n"
                 << "Тоны: спокойный — " << tones[MessageTone::Calm]
                 << ", мотивирующий — " << tones[MessageTone::Motivational]
                 << ", юмор — " << tones[MessageTone::Humor];
            SendHtml(bot, message->chat->id, text.str());
        }
    );

    bot.getEvents().onCommand(
        "users",
        [&bot, &repository, admin_user_id](TgBot::Message::Ptr message) {
            if (!IsAdmin(message, admin_user_id)) {
                return;
            }
            auto users = repository.GetUsers();
            std::sort(users.begin(), users.end(), [](const User& left, const User& right) {
                return left.created_at.value_or(0) > right.created_at.value_or(0);
            });
            std::ostringstream text;
            text << "<b>Последние пользователи</b>\n";
            const std::size_t limit = std::min<std::size_t>(30, users.size());
            for (std::size_t index = 0; index < limit; ++index) {
                text << '\n' << index + 1 << ". " << UserLink(users[index]);
                if (!users[index].username.empty()) {
                    text << " (@" << EscapeHtml(users[index].username) << ')';
                }
                text << "\n<code>" << users[index].user_id << "</code> · "
                     << FormatTime(users[index].created_at);
            }
            SendHtml(bot, message->chat->id, text.str());
        }
    );

    bot.getEvents().onCommand(
        "referrals",
        [&bot, &repository, admin_user_id](TgBot::Message::Ptr message) {
            if (!IsAdmin(message, admin_user_id)) {
                return;
            }
            const auto users = repository.GetUsers();
            std::unordered_map<std::int64_t, int> counts;
            std::unordered_map<std::int64_t, const User*> by_id;
            for (const auto& user : users) {
                by_id[user.user_id] = &user;
                if (user.referred_by) {
                    ++counts[*user.referred_by];
                }
            }
            std::vector<std::pair<std::int64_t, int>> ranking(
                counts.begin(),
                counts.end()
            );
            std::sort(ranking.begin(), ranking.end(), [](const auto& left, const auto& right) {
                return left.second > right.second;
            });
            std::ostringstream text;
            text << "<b>Приглашения</b>\n";
            if (ranking.empty()) {
                text << "\nПока никто никого не пригласил.";
            }
            for (std::size_t index = 0; index < ranking.size(); ++index) {
                const auto [user_id, count] = ranking[index];
                text << '\n' << index + 1 << ". ";
                if (const auto found = by_id.find(user_id); found != by_id.end()) {
                    text << UserLink(*found->second);
                } else {
                    text << "<code>" << user_id << "</code>";
                }
                text << " — <b>" << count << "</b>";
            }
            SendHtml(bot, message->chat->id, text.str());
        }
    );

    bot.getEvents().onCommand(
        "user",
        [&bot, &repository, admin_user_id](TgBot::Message::Ptr message) {
            if (!IsAdmin(message, admin_user_id)) {
                return;
            }
            const auto separator = message->text.find(' ');
            std::int64_t user_id = 0;
            if (separator == std::string::npos) {
                bot.getApi().sendMessage(message->chat->id, "Использование: /user ID");
                return;
            }
            const std::string value = message->text.substr(separator + 1);
            const auto [end, error] = std::from_chars(
                value.data(),
                value.data() + value.size(),
                user_id
            );
            if (error != std::errc{} || end != value.data() + value.size()) {
                bot.getApi().sendMessage(message->chat->id, "Некорректный ID.");
                return;
            }
            const auto user = repository.GetUser(user_id);
            if (!user) {
                bot.getApi().sendMessage(message->chat->id, "Пользователь не найден.");
                return;
            }
            std::ostringstream text;
            text << "<b>" << UserLink(*user) << "</b>\n\n"
                 << "ID: <code>" << user->user_id << "</code>\n"
                 << "Username: " << (user->username.empty()
                     ? "—"
                     : "@" + EscapeHtml(user->username)) << "\n"
                 << "Дата рождения: " << FormatBirthday(user->birthday) << "\n"
                 << "Тон: " << MessageToneLabel(user->message_tone) << "\n"
                 << "Регистрация: " << FormatTime(user->created_at) << "\n"
                 << "Последняя активность: " << FormatTime(user->last_seen_at) << "\n"
                 << "Пригласил: ";
            if (user->referred_by) {
                text << "<code>" << *user->referred_by << "</code>";
            } else {
                text << "—";
            }
            SendHtml(bot, message->chat->id, text.str());
        }
    );
}

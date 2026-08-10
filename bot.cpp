#include "analytics.hpp"
#include "config.hpp"
#include "date_utils.hpp"
#include "mini_app.hpp"
#include "repository.hpp"
#include "user.hpp"
#include "weekly_notifier.hpp"

#include <tgbot/tgbot.h>

#include <algorithm>
#include <chrono>
#include <charconv>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <unordered_map>
#include <utility>

namespace {

constexpr std::string_view kHelpText =
    "Доступные команды:\n\n"
    "/start — открыть календарь или начать регистрацию\n"
    "/help — показать список команд\n"
    "/test_notification — показать следующее уведомление\n"
    "/change_birthday — изменить дату рождения\n"
    "/tone — выбрать тон еженедельных сообщений\n"
    "/delete_me — удалить все свои данные";

bool IsPrivateMessage(const TgBot::Message::Ptr& message) {
    return message && message->chat &&
        message->chat->type == TgBot::Chat::Type::Private;
}

std::int64_t UnixNow() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

TgBot::BotCommand::Ptr MakeBotCommand(
    const std::string& command,
    const std::string& description
) {
    auto bot_command = std::make_shared<TgBot::BotCommand>();
    bot_command->command = command;
    bot_command->description = description;
    return bot_command;
}

void PublishBotCommands(TgBot::Bot& bot) {
    bot.getApi().setMyCommands({
        MakeBotCommand("start", "Открыть календарь"),
        MakeBotCommand("help", "Показать список команд"),
        MakeBotCommand("test_notification", "Проверить уведомление"),
        MakeBotCommand("change_birthday", "Изменить дату рождения"),
        MakeBotCommand("tone", "Выбрать тон сообщений"),
        MakeBotCommand("delete_me", "Удалить мои данные")
    });
}

void RunWeeklyNotifier(
    Config config,
    std::string bot_username
) {
    try {
        Repository repository("users.db");
        TgBot::BoostHttpOnlySslClient http_client;
        TgBot::Bot bot(config.bot_token, http_client);
        WeeklyNotifier notifier(
            bot,
            repository,
            config.mini_app_url,
            config.share_storage_chat_id,
            std::move(bot_username)
        );

        while (true) {
            try {
                notifier.RunIfDue();
            } catch (const std::exception& exception) {
                std::cerr
                    << "Weekly notifier failed: "
                    << exception.what()
                    << '\n';
            }
            std::this_thread::sleep_for(std::chrono::seconds{1});
        }
    } catch (const std::exception& exception) {
        std::cerr
            << "Weekly notifier stopped: "
            << exception.what()
            << '\n';
    }
}

TgBot::InlineKeyboardButton::Ptr MakeCallbackButton(
    const std::string& text,
    const std::string& data
) {
    auto button = std::make_shared<TgBot::InlineKeyboardButton>();
    button->text = text;
    button->callbackData = data;
    return button;
}

TgBot::InlineKeyboardMarkup::Ptr MakeToneKeyboard() {
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({
        MakeCallbackButton("Спокойный", "tone:calm"),
        MakeCallbackButton("Мотивирующий", "tone:motivational")
    });
    keyboard->inlineKeyboard.push_back({
        MakeCallbackButton("Юмор", "tone:humor")
    });
    return keyboard;
}

TgBot::InlineKeyboardMarkup::Ptr MakeDeleteKeyboard() {
    auto keyboard = std::make_shared<TgBot::InlineKeyboardMarkup>();
    keyboard->inlineKeyboard.push_back({
        MakeCallbackButton("Да, удалить", "delete:confirm"),
        MakeCallbackButton("Отмена", "delete:cancel")
    });
    return keyboard;
}

std::string YearsWord(int years) {
    const int last_two_digits = years % 100;
    if (last_two_digits >= 11 && last_two_digits <= 14) {
        return "лет";
    }

    switch (years % 10) {
        case 1:
            return "год";
        case 2:
        case 3:
        case 4:
            return "года";
        default:
            return "лет";
    }
}

std::string BirthdayChangedMessage(
    std::chrono::sys_days old_birthday,
    std::chrono::sys_days new_birthday
) {
    if (new_birthday == old_birthday) {
        return "Дата не изменилась, но календарь я всё равно перепроверил!";
    }

    const auto earlier = std::chrono::year_month_day{
        std::min(old_birthday, new_birthday)
    };
    const auto later = std::chrono::year_month_day{
        std::max(old_birthday, new_birthday)
    };
    int years = int(later.year()) - int(earlier.year());
    if (later.month() < earlier.month() ||
        (later.month() == earlier.month() && later.day() < earlier.day())) {
        --years;
    }

    if (years == 0) {
        return "Машина времени немного сдвинулась! Дата рождения обновлена.";
    }

    const std::string difference =
        std::to_string(years) + " " + YearsWord(years);
    if (new_birthday > old_birthday) {
        return "Ты омолодел на " + difference + "! Вот это поворот.";
    }

    return "Как же быстро ты состарился — сразу на " + difference + "!";
}

void RegisterHandlers(
    TgBot::Bot& bot,
    Repository& repository,
    const std::string& mini_app_url,
    std::int64_t share_storage_chat_id,
    const std::string& bot_username
) {
    auto changing_birthday =
        std::make_shared<std::unordered_set<std::int64_t>>();
    auto pending_referrers =
        std::make_shared<std::unordered_map<std::int64_t, std::int64_t>>();

    bot.getEvents().onCommand(
        "start",
        [&bot, &repository, mini_app_url, share_storage_chat_id, bot_username,
         changing_birthday, pending_referrers](
            TgBot::Message::Ptr message
        ) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            changing_birthday->erase(message->chat->id);
            const auto user = repository.GetUser(message->chat->id);
            if (user) {
                SendMiniApp(
                    bot,
                    message->chat->id,
                    mini_app_url,
                    user->birthday,
                    share_storage_chat_id,
                    bot_username,
                    "С возвращением! Вот твой календарь жизни."
                );
                return;
            }

            constexpr std::string_view share_prefix = "/start share_";
            const std::string_view text = message->text;
            if (text.starts_with(share_prefix)) {
                const std::string_view value = text.substr(share_prefix.size());
                std::int64_t referrer = 0;
                const auto [end, error] = std::from_chars(
                    value.data(),
                    value.data() + value.size(),
                    referrer
                );
                if (error == std::errc{} && end == value.data() + value.size() &&
                    referrer > 0 && referrer != message->chat->id) {
                    (*pending_referrers)[message->chat->id] = referrer;
                }
            }

            bot.getApi().sendMessage(
                message->chat->id,
                "Привет! Я превращаю жизнь в наглядный календарь: "
                "один квадрат — одна неделя. Каждую новую прожитую неделю "
                "я буду присылать тебе обновлённый календарь.\n\n"
                "Отправь дату рождения в формате ДД.ММ.ГГГГ."
            );
        }
    );

    bot.getEvents().onCommand(
        "help",
        [&bot](TgBot::Message::Ptr message) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            bot.getApi().sendMessage(
                message->chat->id,
                std::string{kHelpText}
            );
        }
    );

    bot.getEvents().onCommand(
        "test_notification",
        [&bot, &repository, mini_app_url, share_storage_chat_id, bot_username](
            TgBot::Message::Ptr message
        ) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            const auto user = repository.GetUser(message->chat->id);
            if (!user) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Сначала отправь дату рождения в формате ДД.ММ.ГГГГ."
                );
                return;
            }

            SendMiniApp(
                bot,
                message->chat->id,
                mini_app_url,
                user->birthday,
                share_storage_chat_id,
                bot_username,
                "Так будет выглядеть следующее уведомление:\n\n" +
                    PreviewWeeklyMessage(user->message_tone),
                false
            );
        }
    );

    bot.getEvents().onCommand(
        "change_birthday",
        [&bot, &repository, changing_birthday](TgBot::Message::Ptr message) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            const std::int64_t user_id = message->chat->id;
            if (!repository.GetUser(user_id)) {
                bot.getApi().sendMessage(
                    user_id,
                    "Сначала отправь дату рождения в формате ДД.ММ.ГГГГ."
                );
                return;
            }

            changing_birthday->insert(user_id);
            bot.getApi().sendMessage(
                user_id,
                "Отправь новую дату рождения в формате ДД.ММ.ГГГГ."
            );
        }
    );

    bot.getEvents().onCommand(
        "tone",
        [&bot, &repository](TgBot::Message::Ptr message) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            const auto user = repository.GetUser(message->chat->id);
            if (!user) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Сначала отправь дату рождения в формате ДД.ММ.ГГГГ."
                );
                return;
            }

            bot.getApi().sendMessage(
                message->chat->id,
                "Сейчас выбран тон: " +
                    std::string{MessageToneLabel(user->message_tone)} +
                    ".\nКакими сделать еженедельные сообщения?",
                nullptr,
                nullptr,
                MakeToneKeyboard()
            );
        }
    );

    bot.getEvents().onCommand(
        "delete_me",
        [&bot, &repository](TgBot::Message::Ptr message) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            if (!repository.GetUser(message->chat->id)) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "У меня пока нет твоих данных — удалять нечего."
                );
                return;
            }

            bot.getApi().sendMessage(
                message->chat->id,
                "Удалить дату рождения, настройки и историю уведомлений?",
                nullptr,
                nullptr,
                MakeDeleteKeyboard()
            );
        }
    );

    bot.getEvents().onCallbackQuery(
        [&bot, &repository, changing_birthday](
            TgBot::CallbackQuery::Ptr query
        ) {
            if (!query->message || !query->from ||
                !IsPrivateMessage(query->message) ||
                query->message->chat->id != query->from->id) {
                bot.getApi().answerCallbackQuery(
                    query->id,
                    "Эта настройка доступна только в личном чате.",
                    true
                );
                return;
            }

            const std::int64_t user_id = query->from->id;
            repository.UpdateProfile(
                user_id,
                query->from->username,
                query->from->firstName,
                query->from->lastName,
                UnixNow()
            );
            const auto edit_message = [&bot, &query](const std::string& text) {
                bot.getApi().editMessageText(
                    text,
                    query->message->chat->id,
                    query->message->messageId
                );
            };

            if (query->data == "delete:cancel") {
                edit_message("Удаление отменено. Твои данные на месте.");
                bot.getApi().answerCallbackQuery(query->id);
                return;
            }
            if (query->data == "delete:confirm") {
                if (repository.DeleteUser(user_id)) {
                    changing_birthday->erase(user_id);
                    edit_message(
                        "Все данные удалены. Если захочешь вернуться — "
                        "отправь /start."
                    );
                    bot.getApi().answerCallbackQuery(query->id, "Данные удалены");
                } else {
                    bot.getApi().answerCallbackQuery(
                        query->id,
                        "Не удалось удалить данные.",
                        true
                    );
                }
                return;
            }

            constexpr std::string_view prefix = "tone:";
            if (!std::string_view{query->data}.starts_with(prefix)) {
                return;
            }

            const auto tone = ParseMessageTone(
                std::string_view{query->data}.substr(prefix.size())
            );
            if (!tone || !repository.UpdateMessageTone(user_id, *tone)) {
                bot.getApi().answerCallbackQuery(
                    query->id,
                    "Не удалось изменить тон.",
                    true
                );
                return;
            }

            edit_message(
                "Готово! Тон еженедельных сообщений: " +
                std::string{MessageToneLabel(*tone)} + "."
            );
            bot.getApi().answerCallbackQuery(query->id, "Настройка сохранена");
        }
    );

    bot.getEvents().onAnyMessage(
        [&bot, &repository, mini_app_url, share_storage_chat_id, bot_username,
         changing_birthday, pending_referrers](
            TgBot::Message::Ptr message
        ) {
            if (!IsPrivateMessage(message)) {
                return;
            }
            if (message->from) {
                repository.UpdateProfile(
                    message->from->id,
                    message->from->username,
                    message->from->firstName,
                    message->from->lastName,
                    UnixNow()
                );
            }
            if (message->text.empty() ||
                message->text.starts_with('/')) {
                return;
            }

            const std::int64_t user_id = message->chat->id;
            const auto existing_user = repository.GetUser(user_id);
            const bool is_changing_birthday =
                changing_birthday->contains(user_id);
            if (existing_user && !is_changing_birthday) {
                SendMiniApp(
                    bot,
                    message->chat->id,
                    mini_app_url,
                    existing_user->birthday,
                    share_storage_chat_id,
                    bot_username,
                    "Твой календарь жизни готов."
                );
                return;
            }

            const auto birthday = ParseBirthday(message->text);
            if (!birthday) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Не получилось распознать дату. Проверь её и отправь "
                    "ещё раз в формате ДД.ММ.ГГГГ, например 21.05.1990."
                );
                return;
            }

            const auto today = std::chrono::floor<std::chrono::days>(
                std::chrono::system_clock::now()
            );
            if (IsOlderThan(*birthday, today, 80)) {
                bot.getApi().sendMessage(
                    user_id,
                    "Бот не ожидал встретить здесь такого динозавра! "
                    "Пришли другую дату — не старше 80 лет."
                );
                return;
            }

            const std::int64_t lived_weeks = WholeWeeksBetween(
                *birthday,
                today
            );
            const std::int64_t elapsed_weeks = ElapsedWeeksBetween(
                *birthday,
                today
            );

            if (existing_user) {
                if (!repository.UpdateBirthday(
                        user_id,
                        *birthday,
                        lived_weeks,
                        elapsed_weeks
                    )) {
                    bot.getApi().sendMessage(
                        user_id,
                        "Не удалось изменить дату рождения. Попробуй ещё раз."
                    );
                    return;
                }

                changing_birthday->erase(user_id);
                SendMiniApp(
                    bot,
                    user_id,
                    mini_app_url,
                    *birthday,
                    share_storage_chat_id,
                    bot_username,
                    BirthdayChangedMessage(existing_user->birthday, *birthday)
                );
                return;
            }

            const std::int64_t now = UnixNow();
            const User user{
                .user_id = user_id,
                .birthday = *birthday,
                .last_notified_week = lived_weeks,
                .last_notified_elapsed_week = elapsed_weeks,
                .referred_by = pending_referrers->contains(user_id)
                    ? std::optional<std::int64_t>{pending_referrers->at(user_id)}
                    : std::nullopt,
                .username = message->from ? message->from->username : "",
                .first_name = message->from ? message->from->firstName : "",
                .last_name = message->from ? message->from->lastName : "",
                .created_at = now,
                .last_seen_at = now
            };

            if (!repository.AddUser(user)) {
                bot.getApi().sendMessage(
                    message->chat->id,
                    "Не удалось сохранить дату рождения. Попробуй ещё раз."
                );
                return;
            }

            pending_referrers->erase(user_id);

            SendMiniApp(
                bot,
                message->chat->id,
                mini_app_url,
                *birthday,
                share_storage_chat_id,
                bot_username,
                "Готово! Дата сохранена — вот твой календарь жизни. "
                "Теперь каждую новую прожитую неделю я буду присылать "
                "обновлённую визуализацию."
            );
        }
    );
}

}  // namespace

int main() {
    try {
        const Config config = LoadConfig(".env");
        Repository repository("users.db");
        TgBot::BoostHttpOnlySslClient http_client;
        TgBot::Bot bot(config.bot_token, http_client);
        const std::string bot_username = bot.getApi().getMe()->username;
        RegisterAnalyticsHandlers(bot, repository, config.admin_user_id);
        RegisterHandlers(
            bot,
            repository,
            config.mini_app_url,
            config.share_storage_chat_id,
            bot_username
        );
        PublishBotCommands(bot);
        std::thread(
            RunWeeklyNotifier,
            config,
            bot_username
        ).detach();

        std::cout << "Bot started: @" << bot_username << '\n';
        TgBot::TgLongPoll long_poll(bot);
        while (true) {
            long_poll.start();
        }
    } catch (const std::exception& exception) {
        std::cerr << "Fatal error: " << exception.what() << '\n';
        return 1;
    }
}

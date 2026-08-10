#include "weekly_notifier.hpp"

#include "date_utils.hpp"
#include "mini_app.hpp"
#include "repository.hpp"

#include <tgbot/tgbot.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <random>
#include <string>
#include <utility>

namespace {

constexpr auto kCheckInterval = std::chrono::minutes{5};
constexpr auto kNotificationHourUtc = std::chrono::hours{6};

constexpr std::array<const char*, 6> kCalmMessages{
    "Прошла ещё одна неделя — загляни в свой календарь жизни.",
    "Новая неделя жизни заполнена. Самое время посмотреть на картину целиком.",
    "Плюс одна прожитая неделя. Надеюсь, она была хорошей!",
    "Ещё один квадратик стал частью истории твоей жизни.",
    "Время не стоит на месте: прошла ещё одна твоя неделя.",
    "Ещё семь дней остались позади. Вот твой обновлённый календарь."
};

constexpr std::array<const char*, 6> kMotivationalMessages{
    "Ты прошёл ещё одну неделю. Продолжай двигаться к тому, что важно!",
    "Новая неделя — новый квадрат и ещё один шанс сделать что-то значимое.",
    "Ещё семь дней опыта позади. Пусть следующие семь приблизят тебя к цели.",
    "Одна неделя завершилась. Постарайся сделать следующую запоминающейся.",
    "Календарь обновился — самое время выбрать один хороший шаг на эту неделю.",
    "Ты стал на неделю ближе к своим целям. Главное — не останавливаться."
};

constexpr std::array<const char*, 6> kHumorMessages{
    "Ещё одна неделя умерла, а ты пока нет. Неплохой результат!",
    "Минус неделя из оставшегося запаса. Зато календарь становится красивее.",
    "Твой срок годности сократился ещё на семь дней. Держишься молодцом!",
    "Смерть перенесла встречу ещё на неделю. Похоже, у неё плотный график.",
    "Ты стал на семь дней ближе к пенсии. Надеюсь, она всё ещё существует.",
    "Календарь закрасил ещё один квадрат. Не переживай, он просто ведёт счёт."
};

template <std::size_t Size>
std::string SelectRandom(const std::array<const char*, Size>& messages) {
    static std::mt19937 generator{std::random_device{}()};
    std::uniform_int_distribution<std::size_t> distribution(
        0,
        messages.size() - 1
    );
    return messages[distribution(generator)];
}

}  // namespace

std::string SelectRandomWeeklyMessage(MessageTone tone) {
    switch (tone) {
        case MessageTone::Calm:
            return SelectRandom(kCalmMessages);
        case MessageTone::Motivational:
            return SelectRandom(kMotivationalMessages);
        case MessageTone::Humor:
            return SelectRandom(kHumorMessages);
    }
}

std::string PreviewWeeklyMessage(MessageTone tone) {
    switch (tone) {
        case MessageTone::Calm:
            return "Прошла ещё одна неделя. Вот твой обновлённый календарь жизни.";
        case MessageTone::Motivational:
            return "Ещё одна неделя позади — продолжай двигаться вперёд!";
        case MessageTone::Humor:
            return "Ты стал старше ещё на неделю. Пока полёт нормальный!";
    }
}

WeeklyNotifier::WeeklyNotifier(
    TgBot::Bot& bot,
    Repository& repository,
    std::string mini_app_url,
    std::int64_t share_storage_chat_id,
    std::string bot_username
)
    : bot_(bot),
      repository_(repository),
      mini_app_url_(std::move(mini_app_url)),
      share_storage_chat_id_(share_storage_chat_id),
      bot_username_(std::move(bot_username)) {
}

void WeeklyNotifier::RunIfDue() {
    const auto now = std::chrono::steady_clock::now();
    if (now < next_check_) {
        return;
    }

    next_check_ = now + kCheckInterval;
    NotifyUsers();
}

void WeeklyNotifier::NotifyUsers() {
    const auto now = std::chrono::system_clock::now();
    const auto today = std::chrono::floor<std::chrono::days>(now);
    if (now - today < kNotificationHourUtc) {
        return;
    }

    for (const auto& user : repository_.GetUsers()) {
        if (!user.notifications_enabled) {
            continue;
        }

        const std::int64_t current_week = ElapsedWeeksBetween(
            user.birthday,
            today
        );

        if (!user.last_notified_elapsed_week) {
            repository_.SetLastNotifiedElapsedWeek(user.user_id, current_week);
            continue;
        }
        if (
            current_week == 0 ||
            current_week <= *user.last_notified_elapsed_week
        ) {
            continue;
        }

        try {
            // Fail fast before preparing and uploading a personalized card.
            bot_.getApi().sendChatAction(user.user_id, "typing");
            SendMiniApp(
                bot_,
                user.user_id,
                mini_app_url_,
                user.birthday,
                share_storage_chat_id_,
                bot_username_,
                SelectRandomWeeklyMessage(user.message_tone)
            );
            repository_.SetLastNotifiedElapsedWeek(user.user_id, current_week);
        } catch (const std::exception& exception) {
            const std::string error = exception.what();
            if (error.find("bot was blocked by the user") != std::string::npos) {
                repository_.SetNotificationsEnabled(user.user_id, false);
            }
            std::cerr
                << "Weekly notification failed for user "
                << user.user_id
                << ": "
                << error
                << '\n';
        }
    }
}

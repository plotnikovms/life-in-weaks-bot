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
#include <string>
#include <utility>

namespace {

constexpr auto kCheckInterval = std::chrono::minutes{5};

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
std::string SelectFrom(
    const std::array<const char*, Size>& messages,
    std::int64_t user_id,
    std::int64_t week
) {
    const auto index = static_cast<std::size_t>(
        (static_cast<std::uint64_t>(user_id) +
         static_cast<std::uint64_t>(week)) % messages.size()
    );
    return messages[index];
}

std::string SelectMessage(
    MessageTone tone,
    std::int64_t user_id,
    std::int64_t week
) {
    switch (tone) {
        case MessageTone::Calm:
            return SelectFrom(kCalmMessages, user_id, week);
        case MessageTone::Motivational:
            return SelectFrom(kMotivationalMessages, user_id, week);
        case MessageTone::Humor:
            return SelectFrom(kHumorMessages, user_id, week);
    }
}

}  // namespace

WeeklyNotifier::WeeklyNotifier(
    TgBot::Bot& bot,
    Repository& repository,
    std::string mini_app_url
)
    : bot_(bot),
      repository_(repository),
      mini_app_url_(std::move(mini_app_url)) {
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
    const auto today = std::chrono::floor<std::chrono::days>(
        std::chrono::system_clock::now()
    );

    for (const auto& user : repository_.GetUsers()) {
        const std::int64_t current_week = WholeWeeksBetween(
            user.birthday,
            today
        );

        if (!user.last_notified_week) {
            repository_.SetLastNotifiedWeek(user.user_id, current_week);
            continue;
        }
        if (current_week == 0 || current_week <= *user.last_notified_week) {
            continue;
        }

        try {
            SendMiniApp(
                bot_,
                user.user_id,
                mini_app_url_,
                user.birthday,
                SelectMessage(user.message_tone, user.user_id, current_week)
            );
            repository_.SetLastNotifiedWeek(user.user_id, current_week);
        } catch (const std::exception& exception) {
            std::cerr
                << "Weekly notification failed for user "
                << user.user_id
                << ": "
                << exception.what()
                << '\n';
        }
    }
}

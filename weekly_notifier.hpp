#pragma once

#include <chrono>
#include <string>

#include "message_tone.hpp"

namespace TgBot {
class Bot;
}

class Repository;

std::string SelectRandomWeeklyMessage(MessageTone tone);
std::string PreviewWeeklyMessage(MessageTone tone);

class WeeklyNotifier {
  public:
    WeeklyNotifier(
        TgBot::Bot& bot,
        Repository& repository,
        std::string mini_app_url
    );

    void RunIfDue();

  private:
    void NotifyUsers();

    TgBot::Bot& bot_;
    Repository& repository_;
    std::string mini_app_url_;
    std::chrono::steady_clock::time_point next_check_{};
};

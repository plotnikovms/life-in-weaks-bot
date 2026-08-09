#pragma once

#include <chrono>
#include <cstdint>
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
        std::string mini_app_url,
        std::int64_t share_storage_chat_id,
        std::string bot_username
    );

    void RunIfDue();

  private:
    void NotifyUsers();

    TgBot::Bot& bot_;
    Repository& repository_;
    std::string mini_app_url_;
    std::int64_t share_storage_chat_id_;
    std::string bot_username_;
    std::chrono::steady_clock::time_point next_check_{};
};

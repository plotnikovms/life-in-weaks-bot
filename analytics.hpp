#pragma once

#include <cstdint>

namespace TgBot {
class Bot;
}

class Repository;

void RegisterAnalyticsHandlers(
    TgBot::Bot& bot,
    Repository& repository,
    std::int64_t admin_user_id
);

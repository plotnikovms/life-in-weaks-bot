#include "repository.hpp"

#include <cassert>
#include <chrono>

int main() {
    Repository repository(":memory:");
    const User user{
        .user_id = 42,
        .birthday = std::chrono::sys_days{
            std::chrono::year{2000} / 1 / 1
        },
        .last_notified_week = 100,
        .last_notified_elapsed_week = 100
    };

    assert(repository.AddUser(user));
    assert(repository.GetUser(42)->notifications_enabled);

    assert(repository.SetNotificationsEnabled(42, false));
    assert(!repository.GetUser(42)->notifications_enabled);

    assert(repository.UpdateProfile(42, "user", "First", "Last", 1));
    assert(repository.GetUser(42)->notifications_enabled);
}

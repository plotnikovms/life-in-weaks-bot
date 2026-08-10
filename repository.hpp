#pragma once

#include "user.hpp"

#include <cstdint>
#include <optional>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

class Repository {
  public:
    explicit Repository(const char* db_name);
    ~Repository();

    Repository(const Repository&) = delete;
    Repository& operator=(const Repository&) = delete;

    bool AddUser(const User& user) const noexcept;
    std::optional<User> GetUser(std::int64_t user_id) const noexcept;
    bool UpdateBirthday(
        std::int64_t user_id,
        std::chrono::sys_days birthday,
        std::int64_t last_notified_week,
        std::int64_t last_notified_elapsed_week
    ) const noexcept;
    bool UpdateMessageTone(
        std::int64_t user_id,
        MessageTone tone
    ) const noexcept;
    bool DeleteUser(std::int64_t user_id) const noexcept;
    std::vector<User> GetUsers() const;
    bool SetLastNotifiedElapsedWeek(
        std::int64_t user_id,
        std::int64_t week
    ) const noexcept;
    bool SetNotificationsEnabled(
        std::int64_t user_id,
        bool enabled
    ) const noexcept;
    bool UpdateProfile(
        std::int64_t user_id,
        const std::string& username,
        const std::string& first_name,
        const std::string& last_name,
        std::int64_t last_seen_at
    ) const noexcept;

  private:
    void Close() noexcept;

    sqlite3* db_ = nullptr;
    sqlite3_stmt* stmt_add_ = nullptr;
    sqlite3_stmt* stmt_get_ = nullptr;
    sqlite3_stmt* stmt_get_all_ = nullptr;
    sqlite3_stmt* stmt_update_birthday_ = nullptr;
    sqlite3_stmt* stmt_update_tone_ = nullptr;
    sqlite3_stmt* stmt_delete_user_ = nullptr;
    sqlite3_stmt* stmt_set_last_notified_elapsed_week_ = nullptr;
    sqlite3_stmt* stmt_set_notifications_enabled_ = nullptr;
    sqlite3_stmt* stmt_update_profile_ = nullptr;
};

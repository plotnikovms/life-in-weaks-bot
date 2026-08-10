#include "repository.hpp"

#include "message_tone.hpp"

#include <sqlite3.h>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

void CheckSqlite(int result, sqlite3* db, const char* operation) {
    if (result != SQLITE_OK) {
        throw std::runtime_error(
            std::string(operation) + ": " + sqlite3_errmsg(db)
        );
    }
}

void ResetStatement(sqlite3_stmt* statement) noexcept {
    sqlite3_reset(statement);
    sqlite3_clear_bindings(statement);
}

bool HasColumn(sqlite3* db, const char* table, const char* column) {
    sqlite3_stmt* statement = nullptr;
    CheckSqlite(
        sqlite3_prepare_v2(
            db,
            (std::string("pragma table_info(") + table + ")").c_str(),
            -1,
            &statement,
            nullptr
        ),
        db,
        "read table info failed"
    );

    bool found = false;
    while (sqlite3_step(statement) == SQLITE_ROW) {
        const auto* name = sqlite3_column_text(statement, 1);
        if (name != nullptr && column == std::string{
                reinterpret_cast<const char*>(name)
            }) {
            found = true;
            break;
        }
    }
    sqlite3_finalize(statement);
    return found;
}

User ReadUser(sqlite3_stmt* statement) {
    std::optional<std::int64_t> last_notified_week;
    if (sqlite3_column_type(statement, 2) != SQLITE_NULL) {
        last_notified_week = sqlite3_column_int64(statement, 2);
    }

    MessageTone tone = MessageTone::Calm;
    const auto* tone_text = sqlite3_column_text(statement, 3);
    if (tone_text != nullptr) {
        tone = ParseMessageTone(
            reinterpret_cast<const char*>(tone_text)
        ).value_or(MessageTone::Calm);
    }

    const auto read_text = [statement](int column) {
        const auto* value = sqlite3_column_text(statement, column);
        return value == nullptr
            ? std::string{}
            : std::string{reinterpret_cast<const char*>(value)};
    };
    const auto read_optional_integer = [statement](int column) {
        return sqlite3_column_type(statement, column) == SQLITE_NULL
            ? std::optional<std::int64_t>{}
            : std::optional<std::int64_t>{sqlite3_column_int64(statement, column)};
    };

    return User{
        .user_id = sqlite3_column_int64(statement, 0),
        .birthday = std::chrono::sys_days{
            std::chrono::days{sqlite3_column_int64(statement, 1)}
        },
        .last_notified_week = last_notified_week,
        .last_notified_elapsed_week = read_optional_integer(10),
        .message_tone = tone,
        .referred_by = read_optional_integer(4),
        .username = read_text(5),
        .first_name = read_text(6),
        .last_name = read_text(7),
        .created_at = read_optional_integer(8),
        .last_seen_at = read_optional_integer(9),
        .notifications_enabled = sqlite3_column_int(statement, 11) != 0
    };
}

}  // namespace

Repository::Repository(const char* db_name) {
    try {
        CheckSqlite(sqlite3_open(db_name, &db_), db_, "sqlite3_open failed");
        CheckSqlite(
            sqlite3_busy_timeout(db_, 5000),
            db_,
            "set sqlite busy timeout failed"
        );
        CheckSqlite(
            sqlite3_exec(
                db_,
                "create table if not exists users ("
                "user_id integer primary key, birthday integer not null, "
                "last_notified_week integer, "
                "message_tone text not null default 'calm', "
                "referred_by integer, username text, first_name text, "
                "last_name text, created_at integer, last_seen_at integer, "
                "last_notified_elapsed_week integer, "
                "notifications_enabled integer not null default 1)",
                nullptr,
                nullptr,
                nullptr
            ),
            db_,
            "create users table failed"
        );
        if (!HasColumn(db_, "users", "last_notified_week")) {
            CheckSqlite(
                sqlite3_exec(
                    db_,
                    "alter table users add column last_notified_week integer",
                    nullptr,
                    nullptr,
                    nullptr
                ),
                db_,
                "add last_notified_week column failed"
            );
        }
        if (!HasColumn(db_, "users", "last_notified_elapsed_week")) {
            CheckSqlite(
                sqlite3_exec(
                    db_,
                    "alter table users add column "
                    "last_notified_elapsed_week integer",
                    nullptr,
                    nullptr,
                    nullptr
                ),
                db_,
                "add elapsed notification week column failed"
            );
        }
        if (!HasColumn(db_, "users", "notifications_enabled")) {
            CheckSqlite(
                sqlite3_exec(
                    db_,
                    "alter table users add column notifications_enabled "
                    "integer not null default 1",
                    nullptr,
                    nullptr,
                    nullptr
                ),
                db_,
                "add notifications enabled column failed"
            );
        }
        if (!HasColumn(db_, "users", "message_tone")) {
            CheckSqlite(
                sqlite3_exec(
                    db_,
                    "alter table users add column message_tone text "
                    "not null default 'calm'",
                    nullptr,
                    nullptr,
                    nullptr
                ),
                db_,
                "add message_tone column failed"
            );
        }
        if (!HasColumn(db_, "users", "referred_by")) {
            CheckSqlite(
                sqlite3_exec(
                    db_,
                    "alter table users add column referred_by integer",
                    nullptr,
                    nullptr,
                    nullptr
                ),
                db_,
                "add referred_by column failed"
            );
        }
        const std::pair<const char*, const char*> profile_columns[]{
            {"username", "alter table users add column username text"},
            {"first_name", "alter table users add column first_name text"},
            {"last_name", "alter table users add column last_name text"},
            {"created_at", "alter table users add column created_at integer"},
            {"last_seen_at", "alter table users add column last_seen_at integer"}
        };
        for (const auto& [column, sql] : profile_columns) {
            if (!HasColumn(db_, "users", column)) {
                CheckSqlite(
                    sqlite3_exec(db_, sql, nullptr, nullptr, nullptr),
                    db_,
                    "add analytics column failed"
                );
            }
        }
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "insert into users "
                "(user_id, birthday, last_notified_week, message_tone, "
                "referred_by, username, first_name, last_name, created_at, "
                "last_seen_at, last_notified_elapsed_week, "
                "notifications_enabled) "
                "values (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                -1,
                &stmt_add_,
                nullptr
            ),
            db_,
            "prepare AddUser failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "select user_id, birthday, last_notified_week, message_tone, "
                "referred_by, username, first_name, last_name, created_at, "
                "last_seen_at, last_notified_elapsed_week, "
                "notifications_enabled "
                "from users where user_id = ?",
                -1,
                &stmt_get_,
                nullptr
            ),
            db_,
            "prepare GetUser failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "select user_id, birthday, last_notified_week, message_tone, "
                "referred_by, username, first_name, last_name, created_at, "
                "last_seen_at, last_notified_elapsed_week, "
                "notifications_enabled "
                "from users",
                -1,
                &stmt_get_all_,
                nullptr
            ),
            db_,
            "prepare GetUsers failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "update users set birthday = ?, last_notified_week = ?, "
                "last_notified_elapsed_week = ? "
                "where user_id = ?",
                -1,
                &stmt_update_birthday_,
                nullptr
            ),
            db_,
            "prepare UpdateBirthday failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "update users set message_tone = ? where user_id = ?",
                -1,
                &stmt_update_tone_,
                nullptr
            ),
            db_,
            "prepare UpdateMessageTone failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "delete from users where user_id = ?",
                -1,
                &stmt_delete_user_,
                nullptr
            ),
            db_,
            "prepare DeleteUser failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "update users set last_notified_elapsed_week = ? "
                "where user_id = ?",
                -1,
                &stmt_set_last_notified_elapsed_week_,
                nullptr
            ),
            db_,
            "prepare SetLastNotifiedElapsedWeek failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "update users set notifications_enabled = ? "
                "where user_id = ?",
                -1,
                &stmt_set_notifications_enabled_,
                nullptr
            ),
            db_,
            "prepare SetNotificationsEnabled failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "update users set username = ?, first_name = ?, last_name = ?, "
                "last_seen_at = ?, notifications_enabled = 1 "
                "where user_id = ?",
                -1,
                &stmt_update_profile_,
                nullptr
            ),
            db_,
            "prepare UpdateProfile failed"
        );
    } catch (...) {
        Close();
        throw;
    }
}

Repository::~Repository() {
    Close();
}

bool Repository::AddUser(const User& user) const noexcept {
    int result = sqlite3_bind_int64(stmt_add_, 1, user.user_id);
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(
            stmt_add_,
            2,
            user.birthday.time_since_epoch().count()
        );
    }
    if (result == SQLITE_OK) {
        if (user.last_notified_week) {
            result = sqlite3_bind_int64(
                stmt_add_,
                3,
                *user.last_notified_week
            );
        } else {
            result = sqlite3_bind_null(stmt_add_, 3);
        }
    }
    if (result == SQLITE_OK) {
        const std::string_view tone = MessageToneToString(user.message_tone);
        result = sqlite3_bind_text(
            stmt_add_,
            4,
            tone.data(),
            static_cast<int>(tone.size()),
            SQLITE_TRANSIENT
        );
    }
    if (result == SQLITE_OK) {
        if (user.referred_by) {
            result = sqlite3_bind_int64(stmt_add_, 5, *user.referred_by);
        } else {
            result = sqlite3_bind_null(stmt_add_, 5);
        }
    }
    const std::string* profile_values[]{
        &user.username,
        &user.first_name,
        &user.last_name
    };
    for (int index = 0; index < 3 && result == SQLITE_OK; ++index) {
        result = sqlite3_bind_text(
            stmt_add_,
            6 + index,
            profile_values[index]->c_str(),
            -1,
            SQLITE_TRANSIENT
        );
    }
    if (result == SQLITE_OK) {
        result = user.created_at
            ? sqlite3_bind_int64(stmt_add_, 9, *user.created_at)
            : sqlite3_bind_null(stmt_add_, 9);
    }
    if (result == SQLITE_OK) {
        result = user.last_seen_at
            ? sqlite3_bind_int64(stmt_add_, 10, *user.last_seen_at)
            : sqlite3_bind_null(stmt_add_, 10);
    }
    if (result == SQLITE_OK) {
        result = user.last_notified_elapsed_week
            ? sqlite3_bind_int64(
                stmt_add_,
                11,
                *user.last_notified_elapsed_week
            )
            : sqlite3_bind_null(stmt_add_, 11);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int(
            stmt_add_,
            12,
            user.notifications_enabled ? 1 : 0
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_add_);
    }

    if (result != SQLITE_DONE) {
        std::cerr << "AddUser failed: " << sqlite3_errmsg(db_) << '\n';
        ResetStatement(stmt_add_);
        return false;
    }

    const bool reset = sqlite3_reset(stmt_add_) == SQLITE_OK;
    sqlite3_clear_bindings(stmt_add_);
    return reset;
}

std::optional<User> Repository::GetUser(std::int64_t user_id) const noexcept {
    int result = sqlite3_bind_int64(stmt_get_, 1, user_id);
    if (result != SQLITE_OK) {
        std::cerr << "GetUser bind failed: " << sqlite3_errmsg(db_) << '\n';
        ResetStatement(stmt_get_);
        return std::nullopt;
    }

    result = sqlite3_step(stmt_get_);
    std::optional<User> user;
    if (result == SQLITE_ROW) {
        user = ReadUser(stmt_get_);
    } else if (result != SQLITE_DONE) {
        std::cerr << "GetUser failed: " << sqlite3_errmsg(db_) << '\n';
    }

    ResetStatement(stmt_get_);
    return user;
}

bool Repository::UpdateBirthday(
    std::int64_t user_id,
    std::chrono::sys_days birthday,
    std::int64_t last_notified_week,
    std::int64_t last_notified_elapsed_week
) const noexcept {
    int result = sqlite3_bind_int64(
        stmt_update_birthday_,
        1,
        birthday.time_since_epoch().count()
    );
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(
            stmt_update_birthday_,
            2,
            last_notified_week
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(
            stmt_update_birthday_,
            3,
            last_notified_elapsed_week
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(stmt_update_birthday_, 4, user_id);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_update_birthday_);
    }

    if (result != SQLITE_DONE) {
        std::cerr << "UpdateBirthday failed: " << sqlite3_errmsg(db_) << '\n';
        ResetStatement(stmt_update_birthday_);
        return false;
    }

    const bool updated = sqlite3_changes(db_) == 1;
    ResetStatement(stmt_update_birthday_);
    return updated;
}

bool Repository::UpdateMessageTone(
    std::int64_t user_id,
    MessageTone tone
) const noexcept {
    const std::string_view value = MessageToneToString(tone);
    int result = sqlite3_bind_text(
        stmt_update_tone_,
        1,
        value.data(),
        static_cast<int>(value.size()),
        SQLITE_TRANSIENT
    );
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(stmt_update_tone_, 2, user_id);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_update_tone_);
    }

    if (result != SQLITE_DONE) {
        std::cerr
            << "UpdateMessageTone failed: "
            << sqlite3_errmsg(db_)
            << '\n';
        ResetStatement(stmt_update_tone_);
        return false;
    }

    const bool updated = sqlite3_changes(db_) == 1;
    ResetStatement(stmt_update_tone_);
    return updated;
}

bool Repository::DeleteUser(std::int64_t user_id) const noexcept {
    int result = sqlite3_bind_int64(stmt_delete_user_, 1, user_id);
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_delete_user_);
    }

    if (result != SQLITE_DONE) {
        std::cerr << "DeleteUser failed: " << sqlite3_errmsg(db_) << '\n';
        ResetStatement(stmt_delete_user_);
        return false;
    }

    const bool deleted = sqlite3_changes(db_) == 1;
    ResetStatement(stmt_delete_user_);
    return deleted;
}

std::vector<User> Repository::GetUsers() const {
    std::vector<User> users;
    int result = SQLITE_ROW;
    while ((result = sqlite3_step(stmt_get_all_)) == SQLITE_ROW) {
        users.push_back(ReadUser(stmt_get_all_));
    }

    if (result != SQLITE_DONE) {
        const std::string error = sqlite3_errmsg(db_);
        ResetStatement(stmt_get_all_);
        throw std::runtime_error("GetUsers failed: " + error);
    }

    ResetStatement(stmt_get_all_);
    return users;
}

bool Repository::SetLastNotifiedElapsedWeek(
    std::int64_t user_id,
    std::int64_t week
) const noexcept {
    int result = sqlite3_bind_int64(
        stmt_set_last_notified_elapsed_week_,
        1,
        week
    );
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(
            stmt_set_last_notified_elapsed_week_,
            2,
            user_id
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_set_last_notified_elapsed_week_);
    }

    if (result != SQLITE_DONE) {
        std::cerr
            << "SetLastNotifiedElapsedWeek failed: "
            << sqlite3_errmsg(db_)
            << '\n';
        ResetStatement(stmt_set_last_notified_elapsed_week_);
        return false;
    }

    const bool updated = sqlite3_changes(db_) == 1;
    ResetStatement(stmt_set_last_notified_elapsed_week_);
    return updated;
}

bool Repository::SetNotificationsEnabled(
    std::int64_t user_id,
    bool enabled
) const noexcept {
    int result = sqlite3_bind_int(
        stmt_set_notifications_enabled_,
        1,
        enabled ? 1 : 0
    );
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(
            stmt_set_notifications_enabled_,
            2,
            user_id
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_set_notifications_enabled_);
    }
    if (result != SQLITE_DONE) {
        std::cerr
            << "SetNotificationsEnabled failed: "
            << sqlite3_errmsg(db_)
            << '\n';
        ResetStatement(stmt_set_notifications_enabled_);
        return false;
    }

    ResetStatement(stmt_set_notifications_enabled_);
    return true;
}

bool Repository::UpdateProfile(
    std::int64_t user_id,
    const std::string& username,
    const std::string& first_name,
    const std::string& last_name,
    std::int64_t last_seen_at
) const noexcept {
    const std::string* values[]{&username, &first_name, &last_name};
    int result = SQLITE_OK;
    for (int index = 0; index < 3 && result == SQLITE_OK; ++index) {
        result = sqlite3_bind_text(
            stmt_update_profile_,
            index + 1,
            values[index]->c_str(),
            -1,
            SQLITE_TRANSIENT
        );
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(stmt_update_profile_, 4, last_seen_at);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_bind_int64(stmt_update_profile_, 5, user_id);
    }
    if (result == SQLITE_OK) {
        result = sqlite3_step(stmt_update_profile_);
    }
    if (result != SQLITE_DONE) {
        std::cerr << "UpdateProfile failed: " << sqlite3_errmsg(db_) << '\n';
        ResetStatement(stmt_update_profile_);
        return false;
    }
    ResetStatement(stmt_update_profile_);
    return true;
}

void Repository::Close() noexcept {
    sqlite3_finalize(stmt_add_);
    sqlite3_finalize(stmt_get_);
    sqlite3_finalize(stmt_get_all_);
    sqlite3_finalize(stmt_update_birthday_);
    sqlite3_finalize(stmt_update_tone_);
    sqlite3_finalize(stmt_delete_user_);
    sqlite3_finalize(stmt_set_last_notified_elapsed_week_);
    sqlite3_finalize(stmt_set_notifications_enabled_);
    sqlite3_finalize(stmt_update_profile_);
    sqlite3_close(db_);
    stmt_add_ = nullptr;
    stmt_get_ = nullptr;
    stmt_get_all_ = nullptr;
    stmt_update_birthday_ = nullptr;
    stmt_update_tone_ = nullptr;
    stmt_delete_user_ = nullptr;
    stmt_set_last_notified_elapsed_week_ = nullptr;
    stmt_set_notifications_enabled_ = nullptr;
    stmt_update_profile_ = nullptr;
    db_ = nullptr;
}

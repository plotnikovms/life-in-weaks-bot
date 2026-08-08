#include "repository.hpp"

#include <sqlite3.h>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>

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

}  // namespace

Repository::Repository(const char* db_name) {
    try {
        CheckSqlite(sqlite3_open(db_name, &db_), db_, "sqlite3_open failed");
        CheckSqlite(
            sqlite3_exec(
                db_,
                "create table if not exists users ("
                "user_id integer primary key, birthday integer not null)",
                nullptr,
                nullptr,
                nullptr
            ),
            db_,
            "create users table failed"
        );
        CheckSqlite(
            sqlite3_prepare_v2(
                db_,
                "insert into users (user_id, birthday) values (?, ?)",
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
                "select birthday from users where user_id = ?",
                -1,
                &stmt_get_,
                nullptr
            ),
            db_,
            "prepare GetUser failed"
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
        user = User{
            .user_id = user_id,
            .birthday = std::chrono::sys_days{
                std::chrono::days{sqlite3_column_int64(stmt_get_, 0)}
            }
        };
    } else if (result != SQLITE_DONE) {
        std::cerr << "GetUser failed: " << sqlite3_errmsg(db_) << '\n';
    }

    ResetStatement(stmt_get_);
    return user;
}

void Repository::Close() noexcept {
    sqlite3_finalize(stmt_add_);
    sqlite3_finalize(stmt_get_);
    sqlite3_close(db_);
    stmt_add_ = nullptr;
    stmt_get_ = nullptr;
    db_ = nullptr;
}

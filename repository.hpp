#pragma once

#include "user.hpp"

#include <cstdint>
#include <optional>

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

  private:
    void Close() noexcept;

    sqlite3* db_ = nullptr;
    sqlite3_stmt* stmt_add_ = nullptr;
    sqlite3_stmt* stmt_get_ = nullptr;
};

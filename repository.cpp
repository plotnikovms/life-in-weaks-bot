#include <sqlite3.h>

#include <chrono>
#include <cstddef>
#include <cstdio>

struct User {
    std::size_t user_id;
    std::chrono::sys_days birthday;
};

class Repository {
  public:
    Repository(const char* db_name) noexcept {
        int res = sqlite3_open(db_name, &db_);
        if (res != SQLITE_OK) {
            std::printf("sqlite3_open failed: %s\n", sqlite3_errmsg(db_));
            return;
        }

        res = sqlite3_exec(
            db_,
            R"(
                create table if not exists users (
                    user_id integer primary key,
                    birthday integer
                );
            )",
            nullptr,
            nullptr,
            nullptr
        );

        if (res != SQLITE_OK) {
            std::printf("sqlite3_exec failed: %s\n", sqlite3_errmsg(db_));
            return;
        }

        res = sqlite3_prepare_v2(
            db_,
            "insert into users (user_id, birthday) values (?, ?)",
            -1,
            &stmt_add_user_,
            nullptr
        );

        if (res != SQLITE_OK) {
            std::printf("sqlite3_prepare_v2 failed: %s\n", sqlite3_errmsg(db_));
        }

        res = sqlite3_prepare_v2(
            db_,
            "select 1 from users where user_id = ?",
            -1,
            &stmt_user_exists_,
            nullptr
        );

        if (res != SQLITE_OK) {
            std::printf("sqlite3_prepare_v2 failed: %s\n", sqlite3_errmsg(db_));
        }
    }

    ~Repository() {
        sqlite3_finalize(stmt_add_user_);
        sqlite3_finalize(stmt_user_exists_);
        sqlite3_close(db_);
    }

    void AddUser(User user) const noexcept {
        int res = sqlite3_bind_int64(
            stmt_add_user_,
            1,
            static_cast<sqlite3_int64>(user.user_id)
        );

        if (res != SQLITE_OK) {
            std::printf("bind user_id failed: %s\n", sqlite3_errmsg(db_));
            return;
        }

        res = sqlite3_bind_int64(
            stmt_add_user_,
            2,
            user.birthday.time_since_epoch().count()
        );

        if (res != SQLITE_OK) {
            std::printf("bind birthday failed: %s\n", sqlite3_errmsg(db_));
            return;
        }

        res = sqlite3_step(stmt_add_user_);
        if (res != SQLITE_DONE) {
            std::printf("sqlite3_step failed: %s\n", sqlite3_errmsg(db_));
        }

        res = sqlite3_reset(stmt_add_user_);
        if (res != SQLITE_OK) {
            std::printf("sqlite3_reset failed: %s\n", sqlite3_errmsg(db_));
        }
    }

    bool HasUser(std::size_t user_id) const noexcept {
        int res = sqlite3_bind_int64(
            stmt_user_exists_,
            1,
            static_cast<sqlite3_int64>(user_id)
        );

        if (res != SQLITE_OK) {
            std::printf("bind user_id failed: %s\n", sqlite3_errmsg(db_));
            return false;
        }

        res = sqlite3_step(stmt_user_exists_);

        bool exists = false;

        if (res == SQLITE_ROW) {
            exists = true;
        } else if (res != SQLITE_DONE) {
            std::printf("sqlite3_step failed: %s\n", sqlite3_errmsg(db_));
        }

        sqlite3_reset(stmt_user_exists_);

        return exists;
    }

  private:
    sqlite3* db_ = nullptr;
    sqlite3_stmt* stmt_add_user_ = nullptr;
    sqlite3_stmt* stmt_user_exists_ = nullptr;
};

// db.hpp — SQLite-backed user storage.
// C++ equivalent of PayBloom's db.php: same table, same seeded demo account.
#pragma once

#include <sqlite3.h>
#include <string>
#include <optional>
#include <stdexcept>
#include <mutex>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "password.hpp"

struct User {
    int id;
    std::string name;
    std::string email;
    std::string password_hash;
    std::string created_at;
};

class Database {
public:
    explicit Database(const std::string &path) {
        if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
            throw std::runtime_error("Could not open database: " + path);
        }
        exec(
            "CREATE TABLE IF NOT EXISTS users ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  name TEXT NOT NULL,"
            "  email TEXT NOT NULL UNIQUE,"
            "  password_hash TEXT NOT NULL,"
            "  created_at TEXT NOT NULL"
            ")");
        seed_demo_account();
    }

    ~Database() {
        if (db_) sqlite3_close(db_);
    }

    // Mirrors auth.php::find_user_by_email()
    std::optional<User> find_user_by_email(const std::string &emailRaw) {
        std::lock_guard<std::mutex> lock(mu_);
        std::string email = normalize_email(emailRaw);
        const char *sql = "SELECT id, name, email, password_hash, created_at FROM users WHERE email = ?";
        sqlite3_stmt *stmt = nullptr;
        sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, email.c_str(), -1, SQLITE_TRANSIENT);

        std::optional<User> result;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            result = row_to_user(stmt);
        }
        sqlite3_finalize(stmt);
        return result;
    }

    std::optional<User> find_user_by_id(int id) {
        std::lock_guard<std::mutex> lock(mu_);
        const char *sql = "SELECT id, name, email, password_hash, created_at FROM users WHERE id = ?";
        sqlite3_stmt *stmt = nullptr;
        sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, id);

        std::optional<User> result;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            result = row_to_user(stmt);
        }
        sqlite3_finalize(stmt);
        return result;
    }

    // Mirrors auth.php::create_user()
    int create_user(const std::string &name, const std::string &emailRaw, const std::string &password) {
        std::lock_guard<std::mutex> lock(mu_);
        std::string email = normalize_email(emailRaw);
        std::string hash = hash_password(password);
        std::string now = iso_now();

        const char *sql = "INSERT INTO users (name, email, password_hash, created_at) VALUES (?, ?, ?, ?)";
        sqlite3_stmt *stmt = nullptr;
        sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, email.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, hash.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, now.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return (int) sqlite3_last_insert_rowid(db_);
    }

    static std::string normalize_email(const std::string &email) {
        std::string trimmed = trim(email);
        std::string lower;
        lower.reserve(trimmed.size());
        for (char c : trimmed) lower += (char) tolower((unsigned char) c);
        return lower;
    }

    static std::string trim(const std::string &s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

private:
    sqlite3 *db_ = nullptr;
    std::mutex mu_;

    void exec(const std::string &sql) {
        char *err = nullptr;
        if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
            std::string msg = err ? err : "unknown sqlite error";
            sqlite3_free(err);
            throw std::runtime_error(msg);
        }
    }

    static std::string iso_now() {
        std::time_t t = std::time(nullptr);
        std::tm tm{};
        gmtime_r(&t, &tm);
        std::ostringstream oss;
        oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S+00:00");
        return oss.str();
    }

    User row_to_user(sqlite3_stmt *stmt) {
        User u;
        u.id = sqlite3_column_int(stmt, 0);
        u.name = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
        u.email = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
        u.password_hash = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 3));
        u.created_at = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 4));
        return u;
    }

    // Mirrors db.php's "seed a demo account" block
    void seed_demo_account() {
        if (find_user_by_email("demo@paybloom.com")) return;
        create_user("Demo User", "demo@paybloom.com", "demo1234");
    }
};

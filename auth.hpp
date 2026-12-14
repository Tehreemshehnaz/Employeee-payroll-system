// auth.hpp — session handling.
// C++ equivalent of PHP's session_start()/$_SESSION, since there is no PHP
// runtime here: a random session id is stored in an HttpOnly cookie and
// mapped server-side to a logged-in user id.
#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <openssl/rand.h>
#include "db.hpp"

inline std::string random_session_id() {
    unsigned char buf[32];
    RAND_bytes(buf, sizeof(buf));
    static const char *hex = "0123456789abcdef";
    std::string out;
    out.reserve(64);
    for (unsigned char b : buf) {
        out += hex[b >> 4];
        out += hex[b & 0xF];
    }
    return out;
}

class SessionStore {
public:
    std::string create(int userId) {
        std::lock_guard<std::mutex> lock(mu_);
        std::string id = random_session_id();
        sessions_[id] = userId;
        return id;
    }

    // Mirrors auth.php::current_user() lookup half
    std::optional<int> user_id_for(const std::string &sessionId) {
        std::lock_guard<std::mutex> lock(mu_);
        auto it = sessions_.find(sessionId);
        if (it == sessions_.end()) return std::nullopt;
        return it->second;
    }

    void destroy(const std::string &sessionId) {
        std::lock_guard<std::mutex> lock(mu_);
        sessions_.erase(sessionId);
    }

private:
    std::unordered_map<std::string, int> sessions_;
    std::mutex mu_;
};

inline std::string cookie_value(const std::string &cookieHeader, const std::string &name) {
    // Parses "a=1; b=2" style Cookie headers.
    size_t pos = 0;
    while (pos < cookieHeader.size()) {
        size_t sep = cookieHeader.find(';', pos);
        std::string part = cookieHeader.substr(pos, sep == std::string::npos ? std::string::npos : sep - pos);
        size_t eq = part.find('=');
        if (eq != std::string::npos) {
            std::string key = Database::trim(part.substr(0, eq));
            if (key == name) return Database::trim(part.substr(eq + 1));
        }
        if (sep == std::string::npos) break;
        pos = sep + 1;
    }
    return "";
}

constexpr const char *kSessionCookieName = "PBSESSID";

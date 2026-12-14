// main.cpp — PayBloom backend, rewritten in C++ (was PHP).
//
// Route-for-route, this mirrors the original PHP files:
//   index.php, login.php, signup.php, auth.php, dashboard.php,
//   logout.php, forgot-password.php, header.php, footer.php, db.php
//
// Same behaviour: SQLite user table with a seeded demo account, session
// cookie login, same validation rules, same page templates and same
// dashboard (the dashboard's employees/attendance/payroll data is
// client-side JS/localStorage in the original project too — that part is
// served as-is and needs no backend).
#include "httplib.h"
#include "db.hpp"
#include "auth.hpp"
#include "render.hpp"

#include <iostream>
#include <filesystem>

namespace fs = std::filesystem;

static Database *g_db = nullptr;
static SessionStore *g_sessions = nullptr;
static Templates *g_tpl = nullptr;

// Mirrors auth.php::current_user()
static std::optional<User> current_user(const httplib::Request &req) {
    std::string sid = cookie_value(req.get_header_value("Cookie"), kSessionCookieName);
    if (sid.empty()) return std::nullopt;
    auto userId = g_sessions->user_id_for(sid);
    if (!userId) return std::nullopt;
    return g_db->find_user_by_id(*userId);
}

static void redirect(httplib::Response &res, const std::string &location) {
    res.status = 302;
    res.set_header("Location", location);
}

// Mirrors auth.php::redirect_if_logged_in()
static bool redirect_if_logged_in(const httplib::Request &req, httplib::Response &res) {
    if (current_user(req)) {
        redirect(res, "/dashboard.php");
        return true;
    }
    return false;
}

// Mirrors auth.php::log_in_as() — sets the session cookie
static void log_in_as(httplib::Response &res, int userId) {
    std::string sid = g_sessions->create(userId);
    res.set_header("Set-Cookie", std::string(kSessionCookieName) + "=" + sid + "; Path=/; HttpOnly; SameSite=Lax");
}

static std::string post_field(const httplib::Request &req, const std::string &name) {
    if (req.has_param(name)) return req.get_param_value(name);
    return "";
}

int main(int argc, char **argv) {
    std::string dataDir = "./data";
    std::string templatesDir = "./templates";
    std::string publicDir = "./public";

    // Hosting platforms like Railway/Render assign a port via the PORT
    // environment variable and route traffic to it. Fall back to a
    // command-line argument, then 8080, for local/manual runs.
    int port = 8080;
    if (const char *envPort = std::getenv("PORT")) {
        port = std::atoi(envPort);
    } else if (argc > 1) {
        port = std::atoi(argv[1]);
    }

    fs::create_directories(dataDir);

    Database db(dataDir + "/app.sqlite");
    SessionStore sessions;
    Templates tpl(templatesDir);
    g_db = &db;
    g_sessions = &sessions;
    g_tpl = &tpl;

    httplib::Server svr;

    // style.css — static asset (equivalent to the plain .css file PHP served directly)
    svr.Get("/style.css", [&](const httplib::Request &, httplib::Response &res) {
        res.set_content(read_file(publicDir + "/style.css"), "text/css");
    });

    // ---------------- index.php ----------------
    auto handle_index = [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;
        std::string page = tpl.page(tpl.index_content, "PayBloom | Payroll Made Simple", "home");
        res.set_content(page, "text/html");
    };
    svr.Get("/", handle_index);
    svr.Get("/index.php", handle_index);

    // ---------------- login.php ----------------
    svr.Get("/login.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;
        std::string content = render(tpl.login_content,
            {{"EMAIL_VALUE", ""}}, {{"ERROR", false}});
        res.set_content(tpl.page(content, "Log In | PayBloom", "login"), "text/html");
    });

    svr.Post("/login.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;

        std::string email = Database::trim(post_field(req, "email"));
        std::string password = post_field(req, "password");
        std::string error;

        if (email.empty() || password.empty()) {
            error = "Please enter your email and password.";
        } else {
            auto user = g_db->find_user_by_email(email);
            if (!user || !verify_password(password, user->password_hash)) {
                error = "Email or password is incorrect.";
            } else {
                log_in_as(res, user->id);
                redirect(res, "/dashboard.php");
                return;
            }
        }

        std::string content = render(tpl.login_content,
            {{"EMAIL_VALUE", html_escape(email)}, {"ERROR_TEXT", html_escape(error)}},
            {{"ERROR", !error.empty()}});
        res.set_content(tpl.page(content, "Log In | PayBloom", "login"), "text/html");
    });

    // ---------------- signup.php ----------------
    svr.Get("/signup.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;
        std::string content = render(tpl.signup_content,
            {{"NAME_VALUE", ""}, {"EMAIL_VALUE", ""}}, {{"ERROR", false}});
        res.set_content(tpl.page(content, "Sign Up | PayBloom", "signup"), "text/html");
    });

    svr.Post("/signup.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;

        std::string name = Database::trim(post_field(req, "name"));
        std::string email = Database::trim(post_field(req, "email"));
        std::string password = post_field(req, "password");
        std::string confirm = post_field(req, "confirm");
        std::string error;

        auto looks_like_email = [](const std::string &e) {
            size_t at = e.find('@');
            return at != std::string::npos && at > 0 && e.find('.', at) != std::string::npos
                   && e.find('.', at) < e.size() - 1;
        };

        if (name.empty() || email.empty() || password.empty()) {
            error = "Please fill in every field.";
        } else if (!looks_like_email(email)) {
            error = "Please enter a valid email address.";
        } else if (password.size() < 6) {
            error = "Password must be at least 6 characters.";
        } else if (password != confirm) {
            error = "Passwords do not match.";
        } else if (g_db->find_user_by_email(email)) {
            error = "An account with this email already exists.";
        } else {
            int userId = g_db->create_user(name, email, password);
            log_in_as(res, userId);
            redirect(res, "/dashboard.php");
            return;
        }

        std::string content = render(tpl.signup_content,
            {{"NAME_VALUE", html_escape(name)}, {"EMAIL_VALUE", html_escape(email)},
             {"ERROR_TEXT", html_escape(error)}},
            {{"ERROR", !error.empty()}});
        res.set_content(tpl.page(content, "Sign Up | PayBloom", "signup"), "text/html");
    });

    // ---------------- forgot-password.php ----------------
    svr.Get("/forgot-password.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;
        std::string content = render(tpl.forgot_content, {}, {{"SENT", false}});
        res.set_content(tpl.page(content, "Reset password | PayBloom", "login"), "text/html");
    });

    svr.Post("/forgot-password.php", [&](const httplib::Request &req, httplib::Response &res) {
        if (redirect_if_logged_in(req, res)) return;
        // demo project: no mail server configured, just acknowledge the request
        std::string content = render(tpl.forgot_content, {}, {{"SENT", true}});
        res.set_content(tpl.page(content, "Reset password | PayBloom", "login"), "text/html");
    });

    // ---------------- dashboard.php ----------------
    svr.Get("/dashboard.php", [&](const httplib::Request &req, httplib::Response &res) {
        auto user = current_user(req);
        if (!user) {
            redirect(res, "/login.php");
            return;
        }
        std::string content = render(tpl.dashboard, {{"USER_EMAIL", html_escape(user->email)}});
        res.set_content(content, "text/html");
    });

    // ---------------- logout.php ----------------
    svr.Get("/logout.php", [&](const httplib::Request &req, httplib::Response &res) {
        std::string sid = cookie_value(req.get_header_value("Cookie"), kSessionCookieName);
        if (!sid.empty()) g_sessions->destroy(sid);
        res.set_header("Set-Cookie", std::string(kSessionCookieName) + "=; Path=/; Max-Age=0");
        redirect(res, "/index.php");
    });

    std::cout << "PayBloom (C++) listening on http://0.0.0.0:" << port << "\n";
    std::cout << "Demo login -> email: demo@paybloom.com  password: demo1234\n";
    svr.listen("0.0.0.0", port);
    return 0;
}

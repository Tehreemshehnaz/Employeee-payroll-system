// render.hpp — tiny template renderer.
// C++ equivalent of PHP's `include` + `<?= htmlspecialchars(...) ?>`: loads
// an .html template from disk, expands {{#SECTION}}...{{/SECTION}} blocks and
// substitutes {{VAR}} placeholders.
#pragma once

#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>

inline std::string read_file(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Missing template: " + path);
    std::ostringstream oss;
    oss << in.rdbuf();
    return oss.str();
}

// Mirrors PHP's htmlspecialchars($value)
inline std::string html_escape(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#039;"; break;
            default: out += c;
        }
    }
    return out;
}

using Vars = std::unordered_map<std::string, std::string>;
using Sections = std::unordered_map<std::string, bool>;

inline std::string render(const std::string &tplIn, const Vars &vars, const Sections &sections = {}) {
    std::string tpl = tplIn;

    // Expand {{#NAME}}...{{/NAME}} blocks first.
    for (const auto &[name, show] : sections) {
        std::string openTag = "{{#" + name + "}}";
        std::string closeTag = "{{/" + name + "}}";
        size_t start = tpl.find(openTag);
        if (start == std::string::npos) continue;
        size_t end = tpl.find(closeTag, start);
        if (end == std::string::npos) continue;

        std::string inner = tpl.substr(start + openTag.size(), end - start - openTag.size());
        std::string replacement = show ? inner : "";
        tpl = tpl.substr(0, start) + replacement + tpl.substr(end + closeTag.size());
    }

    // Then plain {{VAR}} substitutions.
    for (const auto &[key, value] : vars) {
        std::string tag = "{{" + key + "}}";
        size_t pos = 0;
        while ((pos = tpl.find(tag, pos)) != std::string::npos) {
            tpl.replace(pos, tag.size(), value);
            pos += value.size();
        }
    }

    return tpl;
}

class Templates {
public:
    explicit Templates(const std::string &dir) : dir_(dir) {
        header = read_file(dir_ + "/header.html");
        footer = read_file(dir_ + "/footer.html");
        index_content = read_file(dir_ + "/index_content.html");
        login_content = read_file(dir_ + "/login_content.html");
        signup_content = read_file(dir_ + "/signup_content.html");
        forgot_content = read_file(dir_ + "/forgot_content.html");
        dashboard = read_file(dir_ + "/dashboard.html");
    }

    // Mirrors header.php + footer.php wrapping a page's content
    std::string page(const std::string &content, const std::string &pageTitle, const std::string &activeNav) {
        Vars headerVars = {
            {"PAGE_TITLE", html_escape(pageTitle)},
            {"NAV_HOME_ACTIVE", activeNav == "home" ? "active" : ""},
            {"NAV_AUTH_ACTIVE", (activeNav == "signup" || activeNav == "login") ? "active" : ""},
        };
        std::string yearStr = current_year();
        Vars footerVars = {{"YEAR", yearStr}};

        return render(header, headerVars) + content + render(footer, footerVars);
    }

    std::string header, footer, index_content, login_content, signup_content, forgot_content, dashboard;

private:
    std::string dir_;

    static std::string current_year() {
        std::time_t t = std::time(nullptr);
        std::tm tm{};
        gmtime_r(&t, &tm);
        return std::to_string(tm.tm_year + 1900);
    }
};

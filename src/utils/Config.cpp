#include "utils/Config.hpp"

#include <cstdlib>
#include <fstream>
#include <map>

namespace trustbank {
namespace {

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    auto e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

std::map<std::string, std::string> readDotEnv(const std::string& path) {
    std::map<std::string, std::string> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        out[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return out;
}

}  // namespace

Config Config::load() {
    const auto dotenv = readDotEnv(".env");
    auto get = [&](const char* key, const std::string& fallback) {
        if (const char* v = std::getenv(key); v && *v) return std::string(v);
        auto it = dotenv.find(key);
        if (it != dotenv.end() && !it->second.empty()) return it->second;
        return fallback;
    };

    Config cfg;
    cfg.dbPath = get("TRUSTBANK_DB_PATH", cfg.dbPath);
    cfg.frontendDir = get("TRUSTBANK_FRONTEND_DIR", cfg.frontendDir);
    try {
        int p = std::stoi(get("TRUSTBANK_PORT", std::to_string(cfg.port)));
        if (p > 0 && p < 65536) cfg.port = p;
    } catch (...) {
        // keep default on malformed value
    }
    try {
        int t = std::stoi(get("TRUSTBANK_SESSION_TTL_MIN", std::to_string(cfg.sessionTtlMinutes)));
        if (t >= 1 && t <= 1440) cfg.sessionTtlMinutes = t;
    } catch (...) {
    }
    try {
        int r = std::stoi(get("TRUSTBANK_RATE_LIMIT_SCALE", std::to_string(cfg.rateLimitScale)));
        if (r >= 1 && r <= 100000) cfg.rateLimitScale = r;
    } catch (...) {
    }
    const std::string secure = get("TRUSTBANK_COOKIE_SECURE", "false");
    cfg.cookieSecure = (secure == "true" || secure == "1");
    cfg.seedAdminEmail = get("TRUSTBANK_SEED_ADMIN_EMAIL", "");
    cfg.seedAdminPassword = get("TRUSTBANK_SEED_ADMIN_PASSWORD", "");
    return cfg;
}

}  // namespace trustbank

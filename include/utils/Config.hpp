#pragma once
#include <string>

namespace trustbank {

// Runtime configuration. Values come from real environment variables first,
// then from an optional ".env" file in the working directory, then defaults.
struct Config {
    int port = 18080;
    std::string dbPath = "data/trustbank.db";
    std::string frontendDir = "frontend";
    int sessionTtlMinutes = 30;        // idle timeout
    bool cookieSecure = false;         // set TRUSTBANK_COOKIE_SECURE=true when served over HTTPS
    std::string seedAdminEmail;        // optional first-admin bootstrap (hashed on first start)
    std::string seedAdminPassword;

    static Config load();
};

}  // namespace trustbank

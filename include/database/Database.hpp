#pragma once
#include <sqlite3.h>

#include <string>

namespace trustbank {

// RAII wrapper around a SQLite connection (opened in serialized/full-mutex mode
// so Crow's worker threads can share it). Phase 2 adds schema, prepared
// statements and transactions on top of this class.
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    sqlite3* handle() const { return db_; }
    static std::string libraryVersion();
    bool ping() const;  // runs "SELECT 1" to prove the connection works

private:
    sqlite3* db_ = nullptr;
};

}  // namespace trustbank

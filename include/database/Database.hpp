#pragma once
#include <sqlite3.h>

#include <cstdint>
#include <mutex>
#include <string>

namespace trustbank {

// RAII wrapper around one SQLite connection shared by all Crow worker threads.
// SQLite serialises individual calls (full-mutex mode), but a multi-statement
// unit of work (BEGIN..COMMIT) must not interleave with other threads' statements
// on the same connection, so Database::Transaction holds mutex() for its whole
// lifetime and every repository call locks it too (recursive: same thread may nest).
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    sqlite3* handle() const { return db_; }
    std::recursive_mutex& mutex() const { return mutex_; }

    static std::string libraryVersion();
    bool ping() const;                    // runs "SELECT 1"
    void initializeSchema();              // idempotent; applies schema::kSchemaV1
    int schemaVersion() const;            // PRAGMA user_version
    void exec(const std::string& sql);    // for statements without parameters
    std::int64_t lastInsertId() const;
    int changes() const;                  // rows touched by the last statement

    // Scoped database transaction (BEGIN IMMEDIATE). Rolls back automatically
    // unless commit() is called, including when an exception unwinds the scope.
    class Transaction {
    public:
        explicit Transaction(Database& db);
        ~Transaction();
        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;
        void commit();

    private:
        Database& db_;
        std::unique_lock<std::recursive_mutex> lock_;
        bool finished_ = false;
    };

private:
    sqlite3* db_ = nullptr;
    mutable std::recursive_mutex mutex_;
    int txDepth_ = 0;
};

}  // namespace trustbank

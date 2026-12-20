#include "database/Database.hpp"

#include <filesystem>

#include "database/Schema.hpp"
#include "database/Statement.hpp"
#include "utils/Exceptions.hpp"

namespace trustbank {

Database::Database(const std::string& path) {
    if (path != ":memory:") {
        auto parent = std::filesystem::path(path).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
    }
    int rc = sqlite3_open_v2(path.c_str(), &db_,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        std::string msg = db_ ? sqlite3_errmsg(db_) : "out of memory";
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw DatabaseException("Cannot open database '" + path + "': " + msg);
    }
    sqlite3_extended_result_codes(db_, 1);
    sqlite3_busy_timeout(db_, 5000);
    exec("PRAGMA foreign_keys = ON;");
    if (path != ":memory:") exec("PRAGMA journal_mode = WAL;");
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

std::string Database::libraryVersion() { return sqlite3_libversion(); }

bool Database::ping() const {
    std::lock_guard<std::recursive_mutex> g(mutex_);
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT 1", -1, &st, nullptr) != SQLITE_OK) return false;
    bool ok = sqlite3_step(st) == SQLITE_ROW && sqlite3_column_int(st, 0) == 1;
    sqlite3_finalize(st);
    return ok;
}

void Database::exec(const std::string& sql) {
    std::lock_guard<std::recursive_mutex> g(mutex_);
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        std::string msg = err ? err : "unknown error";
        sqlite3_free(err);
        throw DatabaseException("exec failed: " + msg);
    }
}

int Database::schemaVersion() const {
    std::lock_guard<std::recursive_mutex> g(mutex_);
    sqlite3_stmt* st = nullptr;
    int v = 0;
    if (sqlite3_prepare_v2(db_, "PRAGMA user_version", -1, &st, nullptr) == SQLITE_OK &&
        sqlite3_step(st) == SQLITE_ROW) {
        v = sqlite3_column_int(st, 0);
    }
    sqlite3_finalize(st);
    return v;
}

void Database::initializeSchema() {
    std::lock_guard<std::recursive_mutex> g(mutex_);
    if (schemaVersion() >= schema::kVersion) return;
    Transaction tx(*this);
    exec(schema::kSchemaV1);
    exec("PRAGMA user_version = " + std::to_string(schema::kVersion) + ";");
    tx.commit();
}

std::int64_t Database::lastInsertId() const { return sqlite3_last_insert_rowid(db_); }
int Database::changes() const { return sqlite3_changes(db_); }

// ---- Transaction ------------------------------------------------------------

Database::Transaction::Transaction(Database& db) : db_(db), lock_(db.mutex_) {
    if (db_.txDepth_ > 0) throw DatabaseException("nested transactions are not supported");
    db_.exec("BEGIN IMMEDIATE;");
    db_.txDepth_ = 1;
}

void Database::Transaction::commit() {
    if (finished_) return;
    db_.exec("COMMIT;");
    db_.txDepth_ = 0;
    finished_ = true;
}

Database::Transaction::~Transaction() {
    if (!finished_) {
        sqlite3_exec(db_.db_, "ROLLBACK;", nullptr, nullptr, nullptr);  // never throw from a destructor
        db_.txDepth_ = 0;
    }
}

}  // namespace trustbank

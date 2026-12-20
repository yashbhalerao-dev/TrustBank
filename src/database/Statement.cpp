#include "database/Statement.hpp"

#include "utils/Exceptions.hpp"

namespace trustbank {

Statement::Statement(Database& db, const std::string& sql) : db_(db), lock_(db.mutex()) {
    int rc = sqlite3_prepare_v2(db_.handle(), sql.c_str(), -1, &stmt_, nullptr);
    if (rc != SQLITE_OK) {
        throw DatabaseException(std::string("prepare failed: ") + sqlite3_errmsg(db_.handle()) + " [" + sql + "]");
    }
}

Statement::~Statement() {
    if (stmt_) sqlite3_finalize(stmt_);
}

// SQLITE_RANGE is tolerated on purpose: repositories with optional WHERE clauses
// bind a fixed parameter set and the SQL may not reference every index.
static void checkBind(int rc, sqlite3* db) {
    if (rc != SQLITE_OK && rc != SQLITE_RANGE) {
        throw DatabaseException(std::string("bind failed: ") + sqlite3_errmsg(db));
    }
}

Statement& Statement::bind(int index, std::int64_t value) {
    checkBind(sqlite3_bind_int64(stmt_, index, value), db_.handle());
    return *this;
}
Statement& Statement::bind(int index, const std::string& value) {
    checkBind(sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT),
              db_.handle());
    return *this;
}
Statement& Statement::bind(int index, std::nullptr_t) {
    checkBind(sqlite3_bind_null(stmt_, index), db_.handle());
    return *this;
}

void Statement::throwFor(int rc) const {
    const int ext = sqlite3_extended_errcode(db_.handle());
    const std::string detail = sqlite3_errmsg(db_.handle());
    // Extended result codes are on, so mask to the primary code (low byte) first.
    if ((rc & 0xFF) == SQLITE_CONSTRAINT) {
        if (ext == SQLITE_CONSTRAINT_UNIQUE || ext == SQLITE_CONSTRAINT_PRIMARYKEY) {
            throw ConflictException("A record with the same unique value already exists.", "DUPLICATE_ENTRY");
        }
        throw ConflictException("The request violates a data integrity rule.", "CONSTRAINT_VIOLATION");
    }
    throw DatabaseException("step failed (" + std::to_string(rc) + "): " + detail);
}

bool Statement::step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throwFor(rc);
}

void Statement::execute() { step(); }

std::int64_t Statement::getInt(int c) const { return sqlite3_column_int64(stmt_, c); }
std::string Statement::getText(int c) const {
    const unsigned char* t = sqlite3_column_text(stmt_, c);
    return t ? reinterpret_cast<const char*>(t) : "";
}
bool Statement::isNull(int c) const { return sqlite3_column_type(stmt_, c) == SQLITE_NULL; }

}  // namespace trustbank

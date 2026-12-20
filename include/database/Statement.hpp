#pragma once
#include <sqlite3.h>

#include <cstdint>
#include <string>

#include "database/Database.hpp"

namespace trustbank {

// RAII prepared statement. All SQL in the application goes through this class
// with bound parameters (never string concatenation of user input).
// Holds the database mutex for its lifetime so interleaved use from several
// threads on one connection is safe.
class Statement {
public:
    Statement(Database& db, const std::string& sql);
    ~Statement();
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    // 1-based parameter indexes (SQLite convention). Overloads select the type.
    Statement& bind(int index, std::int64_t value);
    Statement& bind(int index, int value) { return bind(index, static_cast<std::int64_t>(value)); }
    Statement& bind(int index, const std::string& value);
    Statement& bind(int index, std::nullptr_t);

    bool step();      // true: a row is available; false: finished. Throws on error.
    void execute();   // step() for statements that return no rows

    // 0-based column access for the current row.
    std::int64_t getInt(int column) const;
    std::string getText(int column) const;
    bool isNull(int column) const;

private:
    [[noreturn]] void throwFor(int rc) const;

    Database& db_;
    std::unique_lock<std::recursive_mutex> lock_;
    sqlite3_stmt* stmt_ = nullptr;
};

}  // namespace trustbank

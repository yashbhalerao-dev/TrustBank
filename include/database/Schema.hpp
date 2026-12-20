#pragma once

namespace trustbank::schema {

// Bump when the schema changes; Database::initializeSchema() applies it when
// PRAGMA user_version is lower. (No migrations yet: version 1 is the first.)
inline constexpr int kVersion = 1;

// Timestamps are ISO-8601 UTC text (sortable). Money columns are INTEGER paise.
inline constexpr const char* kSchemaV1 = R"SQL(
CREATE TABLE IF NOT EXISTS customers (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    full_name     TEXT    NOT NULL CHECK (length(full_name) BETWEEN 2 AND 100),
    email         TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    phone         TEXT    NOT NULL DEFAULT '',
    password_hash TEXT    NOT NULL,
    status        TEXT    NOT NULL DEFAULT 'active' CHECK (status IN ('active','disabled')),
    created_at    TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    updated_at    TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
);

CREATE TABLE IF NOT EXISTS admins (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    full_name     TEXT    NOT NULL,
    email         TEXT    NOT NULL UNIQUE COLLATE NOCASE,
    password_hash TEXT    NOT NULL,
    created_at    TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now'))
);

CREATE TABLE IF NOT EXISTS accounts (
    id             INTEGER PRIMARY KEY AUTOINCREMENT,
    customer_id    INTEGER NOT NULL REFERENCES customers(id) ON DELETE RESTRICT,
    account_number TEXT    NOT NULL UNIQUE,
    account_type   TEXT    NOT NULL CHECK (account_type IN ('savings','current')),
    balance        INTEGER NOT NULL DEFAULT 0,
    status         TEXT    NOT NULL DEFAULT 'active' CHECK (status IN ('active','blocked')),
    created_at     TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    updated_at     TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    -- Defence in depth: savings never negative; current may overdraw up to Rs. 10,000 (1,000,000 paise).
    CHECK ((account_type = 'savings' AND balance >= 0) OR
           (account_type = 'current' AND balance >= -1000000))
);
CREATE INDEX IF NOT EXISTS idx_accounts_customer ON accounts(customer_id);
CREATE INDEX IF NOT EXISTS idx_accounts_status   ON accounts(status);

CREATE TABLE IF NOT EXISTS transactions (
    id                      INTEGER PRIMARY KEY AUTOINCREMENT,
    reference               TEXT    NOT NULL,
    account_id              INTEGER NOT NULL REFERENCES accounts(id) ON DELETE RESTRICT,
    counterparty_account_id INTEGER          REFERENCES accounts(id) ON DELETE RESTRICT,
    type                    TEXT    NOT NULL CHECK (type IN ('deposit','withdrawal','transfer_out','transfer_in')),
    amount                  INTEGER NOT NULL CHECK (amount > 0),
    balance_after           INTEGER NOT NULL,
    description             TEXT    NOT NULL DEFAULT '',
    created_at              TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    -- A transfer writes two rows (out + in) with one shared reference.
    UNIQUE (reference, type)
);
CREATE INDEX IF NOT EXISTS idx_txn_account_created ON transactions(account_id, created_at);
CREATE INDEX IF NOT EXISTS idx_txn_created         ON transactions(created_at);
CREATE INDEX IF NOT EXISTS idx_txn_type            ON transactions(type);
CREATE INDEX IF NOT EXISTS idx_txn_reference       ON transactions(reference);

-- Server-side sessions. `id` is the SHA-256 of the cookie token (the raw token is never stored).
CREATE TABLE IF NOT EXISTS sessions (
    id         TEXT    PRIMARY KEY,
    user_id    INTEGER NOT NULL,
    role       TEXT    NOT NULL CHECK (role IN ('customer','admin')),
    csrf_token TEXT    NOT NULL,
    created_at TEXT    NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    expires_at TEXT    NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_sessions_expires ON sessions(expires_at);
CREATE INDEX IF NOT EXISTS idx_sessions_user    ON sessions(role, user_id);
)SQL";

}  // namespace trustbank::schema

# TrustBank Database Schema

SQLite3, created automatically at startup by `Database::initializeSchema()` (`include/database/Schema.hpp`, `PRAGMA user_version = 1`). Foreign keys are enabled on every connection. Money columns are `INTEGER` **paise**; timestamps are ISO-8601 UTC text.

```mermaid
erDiagram
    customers ||--o{ accounts : owns
    accounts  ||--o{ transactions : "has ledger entries"
    accounts  |o--o{ transactions : "counterparty of"
    customers {
        int id PK
        text full_name
        text email UK "NOCASE"
        text phone
        text password_hash "Argon2id"
        text status "active|disabled"
    }
    admins {
        int id PK
        text full_name
        text email UK
        text password_hash
    }
    accounts {
        int id PK
        int customer_id FK
        text account_number UK
        text account_type "savings|current"
        int balance "paise"
        text status "active|blocked"
    }
    transactions {
        int id PK
        text reference "UNIQUE with type"
        int account_id FK
        int counterparty_account_id FK "nullable"
        text type "deposit|withdrawal|transfer_out|transfer_in"
        int amount "paise, > 0"
        int balance_after "paise"
        text description
    }
    sessions {
        text id PK "SHA-256 of cookie token"
        int user_id
        text role "customer|admin"
        text csrf_token
        text expires_at
    }
```

## Constraints and integrity
- `customers.email` / `admins.email`: UNIQUE, case-insensitive.
- `accounts.account_number`: UNIQUE. `accounts.customer_id` references `customers` (`ON DELETE RESTRICT`).
- Balance CHECK: savings `balance >= 0`; current `balance >= -1000000` (Rs. 10,000 overdraft). The domain classes enforce the same rules first; the CHECK is defence in depth.
- `transactions.amount > 0`; `UNIQUE (reference, type)` allows the two legs of a transfer to share one reference while preventing duplicates.
- All status/type columns have CHECK constraints.

## Indexes
`idx_accounts_customer`, `idx_accounts_status`, `idx_txn_account_created (account_id, created_at)`, `idx_txn_created`, `idx_txn_type`, `idx_txn_reference`, `idx_sessions_expires`, `idx_sessions_user`.

## Transfers
A transfer is one SQLite transaction (`Database::Transaction`, `BEGIN IMMEDIATE`): debit sender, credit receiver, insert `transfer_out` and `transfer_in` ledger rows. Any exception rolls everything back (tested: `db_failed_transfer_rolls_back_both_sides`).

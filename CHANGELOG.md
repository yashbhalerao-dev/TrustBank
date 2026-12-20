# Changelog

## [Unreleased]

### Added (Phase 4-8)
- Savings and Current account creation, unique `TB` account numbers and customer account management.
- Exact integer-paise deposits, withdrawals, account-to-account transfers and shared-reference double-entry ledger records.
- Atomic SQLite `BEGIN IMMEDIATE` operations with automatic rollback.
- Transaction filtering, sorting and pagination, plus CSV statement export.
- Separate admin login, protected customer/account administration, account blocking and transaction monitoring.
- Real dashboard statistics and rule-based high-value suspicious transaction detection.
- Responsive customer/admin SPA with landing, authentication, dashboard, accounts, transfer, statements, profile and team pages.
- Banking/admin integration coverage and Windows setup/run scripts.

### Added (Phase 2)
- SQLite schema v1 (customers, admins, accounts, transactions, sessions) with FKs, CHECKs, unique constraints, indexes; auto-created at startup.
- `Database` transactions (RAII, `BEGIN IMMEDIATE`, auto-rollback) + shared mutex; `Statement` RAII prepared statements with typed binds and error mapping.
- Domain: abstract `User` -> `Customer`/`Admin`; abstract `Account` -> `SavingsAccount`/`CurrentAccount`; `AccountFactory`; `Transaction`; exception hierarchy; integer-paise `Money`.
- Repositories: Customer, Admin, Account, Transaction (filters, search, sort whitelist, pagination, summaries).
- `trustbank_tests` executable (25 tests) registered with CTest; docs/database_schema.md, docs/class_diagram.md.
- `/api/health` now reports `schema_version`.

### Added (Phase 1)
- CMake build (C++17) fetching pinned, hash-verified Crow 1.2.0 + standalone Asio 1.30.2; SQLite3 via find_package.
- `Config` (env vars / `.env`), `Database` (RAII SQLite wrapper), JSON `response` helpers.
- `GET /api/health`, static frontend serving with path-traversal protection, JSON 404 for unknown `/api/*`.
- Placeholder `frontend/index.html`, `scripts/smoke_test.sh` (CTest `smoke_http`), `scripts/setup_windows.bat`, `scripts/run.bat` (untested on Windows).

### Added
- Phase 0: documentation skeleton (README, ROADMAP, CHANGELOG, CONTINUATION_LOG, DECISIONS, ARCHITECTURE).
- `.env.example` with placeholder configuration only; `data/.gitkeep`.

### Changed
- `.gitignore`: ignore `data/*` but keep `data/.gitkeep`; ignore `_deps/`, journal files, generated statements.

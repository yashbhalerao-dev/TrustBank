# TrustBank Architecture

> Phase 0 outline of the intended design; no code exists yet.

```text
Browser (vanilla JS, Fetch API)
   |  JSON over HTTP, cookie session + CSRF header
Controllers   - HTTP parsing and JSON responses
Middleware    - authentication, admin authorization, rate limiting
Services      - business rules
Repositories  - SQL with prepared statements
Database      - SQLite3 connection, schema, transactions
```

Domain: abstract `Account` with `SavingsAccount` and `CurrentAccount`; `Customer`, `Admin`, `Transaction`. Crow serves `frontend/` statically. See DECISIONS.md.

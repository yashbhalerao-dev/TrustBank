# TrustBank Architecture

> Implemented three-layer backend plus a single-page frontend.

```text
Browser (vanilla JS, Fetch API)
   |  JSON over HTTP, cookie session + CSRF header
Controllers   - HTTP parsing and JSON responses
Middleware    - authentication, admin authorization, CSRF, rate limiting
Services      - authentication and banking business rules
Repositories  - SQL with prepared statements
Database      - SQLite3 connection, schema, transactions
```

Domain: abstract `Account` with `SavingsAccount` and `CurrentAccount`; `Customer`, `Admin`, `Transaction`. Crow serves `frontend/` statically. See DECISIONS.md.

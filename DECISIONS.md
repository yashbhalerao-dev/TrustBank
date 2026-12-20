# Technical Decisions

## D-001 Work on `main`, no force-push
Single existing branch `main`; history is never rewritten.

## D-002 Pushing from the sandbox
The sandbox has no git credentials (`git push` fails: could not read Username). The GitHub connector authenticates as `yashbhalerao-dev` but is read-only (403 on writes). A credential with write access is required; until then phase commits stay local.

## D-003 C++17, Crow 1.2.0, standalone Asio
Header-only Crow without Boost keeps Windows/MinGW setup simple. Fetched with CMake FetchContent at pinned versions.

## D-004 SQLite
System `libsqlite3-dev` on Linux; MSYS2 `mingw-w64-x86_64-sqlite3` on Windows; `find_package(SQLite3)`.

## D-005 Argon2id
Argon2 reference implementation built by CMake. Parameters documented when implemented.

## D-006 Money as integer paise
`int64_t` paise everywhere, SQLite `INTEGER`. No floating point for money.

## D-007 Sessions
Server-side `sessions` table, random 256-bit token stored hashed, `HttpOnly; SameSite=Strict` cookie, CSRF header on state-changing requests, separate customer/admin roles.

## D-008 Layers
Controllers -> Services -> Repositories -> Database; domain models (abstract `Account`, `SavingsAccount`, `CurrentAccount`) carry account rules.

## D-009 Static files via catch-all, unknown API via wildcard route
Crow mis-frames JSON bodies written into the catch-all handler's `response&` (headers truncated after Content-Length, no body). Unknown `/api/...` therefore uses a normal wildcard route `/api/<path>`; literal API routes take priority. The catch-all only serves static files (and plain-text 404/405).

## D-010 Dependencies as headers only
Crow's own CMakeLists is not used (`SOURCE_SUBDIR` pointed at a non-existent dir); we add its include path and define `ASIO_STANDALONE`. Archives are SHA256-pinned.

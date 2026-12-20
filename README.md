# TrustBank

**Team NeuroSquad** - Lina, Vaibhav, Aarti, Yash

TrustBank is a full-stack Online Bank Management System built with **C++ (Crow framework)**, **SQLite3** and a **vanilla HTML/CSS/JavaScript** frontend. Customers register, open Savings or Current accounts, deposit, withdraw, transfer money and review statements. Administrators monitor customers, accounts and transactions.

> **Academic disclaimer:** TrustBank is a university banking *simulation*. It is not production banking software and must not be used with real money or real personal data.

## Status

Built phase by phase. See [ROADMAP.md](ROADMAP.md) for current status and [CONTINUATION_LOG.md](CONTINUATION_LOG.md) for the exact repository state and next steps.

**Working now:** customer and admin authentication, Savings and Current accounts, exact-paise deposits and withdrawals, atomic account transfers, paginated transaction history, CSV statements, protected admin operations, real database statistics and a responsive SPA.

## Build and run (Linux / macOS)

Prerequisites: g++ 9+ (C++17), CMake 3.18+, SQLite3 dev package (`libsqlite3-dev`), internet access on first configure (Crow 1.2.0 and Asio 1.30.2 are downloaded and SHA256-verified).

```bash
cmake -S . -B build
cmake --build build -j
./build/trustbank          # then open http://localhost:18080
cd build && ctest --output-on-failure   # HTTP smoke test
```

## Build and run (Windows 11, MSYS2 MinGW-w64)

Install MSYS2, then in the *MSYS2 MINGW64* shell: `pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-make mingw-w64-x86_64-sqlite3`, add `C:\msys64\mingw64\bin` to PATH, then run `scripts\setup_windows.bat` and `scripts\run.bat`. *The Windows scripts have not yet been executed on Windows.*

## Configuration

Environment variables (or a `.env` file in the working directory; see `.env.example`): `TRUSTBANK_PORT` (default 18080), `TRUSTBANK_DB_PATH` (default `data/trustbank.db`), `TRUSTBANK_FRONTEND_DIR` (default `frontend`).

## Demo data

With the server running, seed two demo customers, four accounts, opening deposits and a sample transfer:

```powershell
.\scripts\seed_demo_data.ps1
```

The script prints the generated customer emails and account numbers. Both demo customers use `DemoPass123`. Every run creates new records; it does not delete or overwrite existing data.

## Technology stack

- C++17, Crow 1.2.0 (header-only, standalone Asio), CMake
- SQLite3 with prepared statements and transactions
- Argon2id password hashing
- Vanilla HTML5 / CSS3 / JavaScript (Fetch API), TryGC "Cinematic Momentum" light design system
- Target: Windows 11, GCC/MinGW, VS Code. Local URL: `http://localhost:18080`

## Documentation

[ROADMAP](ROADMAP.md) | [CHANGELOG](CHANGELOG.md) | [CONTINUATION_LOG](CONTINUATION_LOG.md) | [ARCHITECTURE](ARCHITECTURE.md) | [DECISIONS](DECISIONS.md)

## Team

Project: **TrustBank** | Team: **NeuroSquad** (Lina, Vaibhav, Aarti, Yash). Responsibilities will be documented in `docs/team_contributions.md` once the implementation exists.

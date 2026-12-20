# Changelog

## [Unreleased]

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

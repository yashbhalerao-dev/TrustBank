# TrustBank Roadmap

Work is only marked Completed after it is built, tested where applicable, committed AND pushed.

| Phase | Title | Status |
|---|---|---|
| 0 | Repository setup and project inspection | Done locally; NOT pushed (blocked) |
| 1 | Project foundation and build system | Done locally (built, 11 smoke checks pass); NOT pushed (blocked) |
| 2 | Database and C++ OOP architecture | Done locally (25 unit tests pass); NOT pushed (blocked) |
| 3 | Authentication and customer management | Pending |
| 4 | Core banking operations | Pending |
| 5 | Admin system | Pending |
| 6 | Frontend and complete UI/UX | Pending |
| 7 | Statements, security and integration testing | Pending |
| 8 | Final documentation and release readiness | Pending |

## Blocked items

- GitHub push: `git push` has no credentials ("could not read Username"). The GitHub connector returned `403 Resource not accessible by integration` (tree create and contents PUT), later `404 Not Found` on contents PUT. Needs a credential with write access to `yashbhalerao-dev/TrustBank`. All work continues as local commits.

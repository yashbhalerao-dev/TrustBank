# Testing

Run the complete suite:

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Coverage includes:
- Argon2id password hashing and session lifecycle
- Customer/admin role separation and lockouts
- Account rules and polymorphism
- SQLite schema and constraint integrity
- Exact-paise transfer and rollback behavior
- Search, sorting and pagination
- Customer, banking and admin HTTP workflows
- CSV export route
- Invalid input and unauthorized-route behavior

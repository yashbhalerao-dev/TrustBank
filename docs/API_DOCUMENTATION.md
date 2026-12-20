# TrustBank API

All endpoints are JSON unless marked otherwise. State-changing requests require `X-CSRF-Token` and the `tb_session` cookie.

## Authentication
- `POST /api/auth/register` — register a customer
- `POST /api/auth/login` — customer login
- `POST /api/admin/login` — administrator login
- `POST /api/auth/logout` — end the current session
- `GET /api/auth/me` — current identity and CSRF token
- `GET/PUT /api/customer/profile`
- `POST /api/customer/change-password`

## Customer banking
- `GET/POST /api/customer/accounts` — list or create a Savings/Current account
- `GET /api/customer/accounts/<id>` — account details
- `POST /api/customer/accounts/<id>/deposit` — body `{ "amount": "125.50", "description": "" }`
- `POST /api/customer/accounts/<id>/withdraw`
- `POST /api/customer/transfer` — body `{ "fromAccountId": 1, "toAccountNumber": "TB...", "amount": "125.50", "description": "" }`
- `GET /api/customer/transactions` — filters: `type`, `reference`, `from`, `to`, `sort`, `page`, `pageSize`, `descending`
- `GET /api/customer/transactions.csv` — downloadable CSV statement

## Administration
- `GET /api/admin/stats`
- `GET /api/admin/customers?q=&page=&pageSize=`
- `GET /api/admin/customers/<id>`
- `PUT /api/admin/customers/<id>/status` — `{ "status": "active|disabled" }`
- `GET /api/admin/accounts?q=&status=&page=&pageSize=`
- `PUT /api/admin/accounts/<id>/status` — `{ "status": "active|blocked" }`
- `GET /api/admin/transactions`

Money values in API request strings are decimal rupees and are converted to exact integer paise. Money values in API responses use integer `paise` fields plus formatted text fields.

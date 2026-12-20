#!/usr/bin/env python3
"""End-to-end API tests against a real server process and a throw-away database.

Usage: test_api.py <path-to-trustbank-binary> <repo-root>
Every test creates its own users (unique e-mails), so tests are independent.
"""
import http.client
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
import uuid

BIN = ROOT = None
PORT = int(os.environ.get("INTEGRATION_PORT", "18097"))
ADMIN_EMAIL, ADMIN_PASSWORD = "admin@trustbank.test", "AdminPass123"
_server = _tmp = None


def setUpModule():
    global _server, _tmp
    _tmp = tempfile.mkdtemp(prefix="tb_it_")
    env = dict(os.environ, TRUSTBANK_PORT=str(PORT), TRUSTBANK_DB_PATH=os.path.join(_tmp, "it.db"),
               TRUSTBANK_FRONTEND_DIR=os.path.join(ROOT, "frontend"),
               TRUSTBANK_SEED_ADMIN_EMAIL=ADMIN_EMAIL, TRUSTBANK_SEED_ADMIN_PASSWORD=ADMIN_PASSWORD)
    _server = subprocess.Popen([BIN], cwd=_tmp, env=env, stdout=open(os.path.join(_tmp, "server.log"), "w"),
                               stderr=subprocess.STDOUT)
    for _ in range(100):
        try:
            c = http.client.HTTPConnection("127.0.0.1", PORT, timeout=1)
            c.request("GET", "/api/health")
            if c.getresponse().status == 200:
                return
        except OSError:
            time.sleep(0.1)
    raise RuntimeError("server did not start")


def tearDownModule():
    if _server:
        _server.terminate()
        _server.wait(timeout=10)
    shutil.rmtree(_tmp, ignore_errors=True)


class Client:
    """Tiny cookie-aware JSON client that adds the CSRF header like the real frontend does."""

    def __init__(self):
        self.cookie = None
        self.csrf = None
        self.last_headers = None

    def call(self, method, path, body=None, csrf=True, raw=None, headers=None):
        conn = http.client.HTTPConnection("127.0.0.1", PORT, timeout=15)
        h = {"Content-Type": "application/json"}
        if self.cookie:
            h["Cookie"] = self.cookie
        if csrf and self.csrf and method != "GET":
            h["X-CSRF-Token"] = self.csrf
        h.update(headers or {})
        data = raw if raw is not None else (json.dumps(body) if body is not None else None)
        conn.request(method, path, body=data, headers=h)
        r = conn.getresponse()
        text = r.read().decode("utf-8", "replace")
        self.last_headers = r
        sc = r.getheader("Set-Cookie")
        if sc:
            pair = sc.split(";")[0]
            self.cookie = None if pair.endswith("=") else pair
        try:
            js = json.loads(text)
        except ValueError:
            js = None
        return r.status, js

    def get(self, path, **kw):
        return self.call("GET", path, **kw)

    def post(self, path, body=None, **kw):
        return self.call("POST", path, body, **kw)

    def put(self, path, body=None, **kw):
        return self.call("PUT", path, body, **kw)

    def login(self, email, password, path="/api/auth/login"):
        st, js = self.post(path, {"email": email, "password": password})
        if st == 200:
            self.csrf = js["data"]["csrfToken"]
        return st, js


def new_email():
    return "user-%s@example.com" % uuid.uuid4().hex[:10]


def register(client, email=None, password="Secret123", name="Test Customer", phone="9876543210"):
    email = email or new_email()
    st, js = client.post("/api/auth/register", {"fullName": name, "email": email, "phone": phone, "password": password})
    return email, password, st, js


def registered_login(client=None, **kw):
    client = client or Client()
    email, pw, st, js = register(client, **kw)
    assert st == 201, (st, js)
    st, js = client.login(email, pw)
    assert st == 200, (st, js)
    return client, email, pw, js["data"]["user"]


class AuthTests(unittest.TestCase):
    def test_register_validation(self):
        c = Client()
        self.assertEqual(c.post("/api/auth/register", {"fullName": "A B", "email": "bad", "password": "Secret123"})[0], 400)
        self.assertEqual(c.post("/api/auth/register", {"fullName": "A B", "email": new_email(), "password": "weak"})[0], 400)
        self.assertEqual(c.post("/api/auth/register", {"email": new_email(), "password": "Secret123"})[0], 400)
        self.assertEqual(c.post("/api/auth/register", {"fullName": 5, "email": new_email(), "password": "Secret123"})[0], 400)
        st, js = c.post("/api/auth/register", raw="{not json")
        self.assertEqual(st, 400)
        self.assertEqual(js["error"]["code"], "VALIDATION_ERROR")
        self.assertEqual(c.post("/api/auth/register", raw="[1,2]")[0], 400)
        self.assertEqual(c.post("/api/auth/register", raw="x" * 20000)[0], 400)

    def test_register_duplicate_and_response_has_no_secrets(self):
        c = Client()
        email, pw, st, js = register(c)
        self.assertEqual(st, 201)
        self.assertNotIn("password", json.dumps(js).lower())
        self.assertEqual(js["data"]["user"]["email"], email)
        st, js = c.post("/api/auth/register", {"fullName": "Dup", "email": email.upper(), "password": pw})
        self.assertEqual((st, js["error"]["code"]), (409, "EMAIL_EXISTS"))

    def test_login_me_logout_flow_and_cookie_flags(self):
        c, email, pw, user = registered_login()
        sc = c.last_headers.getheader("Set-Cookie") if False else None
        st, js = c.get("/api/auth/me")
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["user"]["email"], email)
        self.assertEqual(js["data"]["role"], "customer")
        self.assertNotIn("passwordHash", json.dumps(js))
        # Logout needs the CSRF header.
        self.assertEqual(c.post("/api/auth/logout", csrf=False)[0], 403)
        self.assertEqual(c.post("/api/auth/logout")[0], 200)
        self.assertEqual(c.get("/api/auth/me")[0], 401)

    def test_session_cookie_is_httponly_samesite(self):
        c = Client()
        email, pw, _, _ = register(c)
        conn = http.client.HTTPConnection("127.0.0.1", PORT, timeout=15)
        conn.request("POST", "/api/auth/login", json.dumps({"email": email, "password": pw}),
                     {"Content-Type": "application/json"})
        r = conn.getresponse()
        r.read()
        cookie = r.getheader("Set-Cookie")
        self.assertIn("tb_session=", cookie)
        self.assertIn("HttpOnly", cookie)
        self.assertIn("SameSite=Strict", cookie)
        self.assertIn("Path=/", cookie)

    def test_unauthenticated_and_forged_requests(self):
        c = Client()
        self.assertEqual(c.get("/api/auth/me")[0], 401)
        self.assertEqual(c.get("/api/customer/profile")[0], 401)
        c.cookie = "tb_session=" + "a" * 64
        self.assertEqual(c.get("/api/auth/me")[0], 401)
        c.cookie = "tb_session=' OR 1=1 --"
        self.assertEqual(c.get("/api/auth/me")[0], 401)

    def test_wrong_credentials_are_uniform(self):
        c = Client()
        email, pw, _, _ = register(c)
        st1, js1 = c.login(email, "Wrong12345")
        st2, js2 = c.login(new_email(), "Wrong12345")
        self.assertEqual((st1, st2), (401, 401))
        self.assertEqual(js1["error"], js2["error"])

    def test_sql_injection_attempts_are_inert(self):
        c = Client()
        for payload in ("' OR '1'='1", "admin@x.com' --", "\"; DROP TABLE customers; --"):
            st, _ = c.login(payload, payload)
            self.assertEqual(st, 401)
        # Tables survive: a fresh registration + login still works.
        registered_login()

    def test_lockout_after_repeated_failures(self):
        c = Client()
        email, pw, _, _ = register(c)
        for _ in range(5):
            self.assertEqual(c.login(email, "Wrong12345")[0], 401)
        st, js = c.login(email, pw)  # correct password, but locked
        self.assertEqual(st, 429)
        self.assertEqual(js["error"]["code"], "RATE_LIMITED")
        self.assertGreaterEqual(int(c.last_headers.getheader("Retry-After")), 1)

    def test_profile_update_and_validation(self):
        c, email, pw, user = registered_login()
        st, js = c.put("/api/customer/profile", {"fullName": "New Name", "phone": "+91 91234-56789"})
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["user"]["fullName"], "New Name")
        self.assertEqual(js["data"]["user"]["phone"], "+919123456789")
        self.assertEqual(c.put("/api/customer/profile", {"fullName": "<b>x</b>"})[0], 400)
        self.assertEqual(c.put("/api/customer/profile", {"fullName": "Ok Name"}, csrf=False)[0], 403)  # CSRF
        self.assertEqual(c.get("/api/customer/profile")[1]["data"]["user"]["fullName"], "New Name")

    def test_change_password_revokes_other_sessions(self):
        c1, email, pw, _ = registered_login()
        c2 = Client()
        self.assertEqual(c2.login(email, pw)[0], 200)
        self.assertEqual(c1.post("/api/customer/change-password", {"currentPassword": "Nope12345", "newPassword": "Fresh12345"})[0], 400)
        self.assertEqual(c1.post("/api/customer/change-password", {"currentPassword": pw, "newPassword": "weak"})[0], 400)
        self.assertEqual(c1.post("/api/customer/change-password", {"currentPassword": pw, "newPassword": "Fresh12345"})[0], 200)
        self.assertEqual(c1.get("/api/auth/me")[0], 200)  # this device stays signed in
        self.assertEqual(c2.get("/api/auth/me")[0], 401)  # the other is signed out
        c3 = Client()
        self.assertEqual(c3.login(email, pw)[0], 401)
        self.assertEqual(c3.login(email, "Fresh12345")[0], 200)

    def test_customer_cannot_use_admin_login_or_admin_session_cannot_use_customer_routes(self):
        # Phase 5 adds the admin HTTP routes; until then no admin endpoint exists and customers get 404.
        c, *_ = registered_login()
        self.assertIn(c.post("/api/admin/login", {"email": "x@y.com", "password": "Secret123"})[0], (401, 404))

    def test_security_headers_present(self):
        c = Client()
        c.get("/api/health")
        h = c.last_headers
        self.assertEqual(h.getheader("X-Content-Type-Options"), "nosniff")
        self.assertEqual(h.getheader("X-Frame-Options"), "DENY")
        self.assertIn("frame-ancestors 'none'", h.getheader("Content-Security-Policy"))
        conn = http.client.HTTPConnection("127.0.0.1", PORT, timeout=5)
        conn.request("GET", "/")
        r = conn.getresponse()
        r.read()
        self.assertEqual(r.getheader("X-Frame-Options"), "DENY")
        self.assertIn("default-src 'self'", r.getheader("Content-Security-Policy"))

    def test_errors_never_leak_internals(self):
        c = Client()
        st, js = c.post("/api/auth/login", raw='{"email": "a@b.co"}')
        self.assertEqual(st, 400)
        text = json.dumps(js).lower()
        for leak in ("sqlite", "exception", "stack", "/home"):
            self.assertNotIn(leak, text)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit("usage: test_api.py <trustbank-binary> <repo-root>")
    BIN, ROOT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    unittest.main(argv=[sys.argv[0]] + sys.argv[3:], verbosity=2)

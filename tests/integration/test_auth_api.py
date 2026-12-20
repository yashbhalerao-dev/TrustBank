import http.client
import json
import unittest

import common
from common import Client, new_email, register, registered_login


def setUpModule():
    common.ensure_server()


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

    def test_login_me_logout_flow(self):
        c, email, pw, user = registered_login()
        st, js = c.get("/api/auth/me")
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["user"]["email"], email)
        self.assertEqual(js["data"]["role"], "customer")
        self.assertNotIn("passwordHash", json.dumps(js))
        self.assertEqual(c.post("/api/auth/logout", csrf=False)[0], 403)  # CSRF header required
        self.assertEqual(c.post("/api/auth/logout")[0], 200)
        self.assertEqual(c.get("/api/auth/me")[0], 401)

    def test_session_cookie_is_httponly_samesite(self):
        c = Client()
        email, pw, _, _ = register(c)
        conn = http.client.HTTPConnection("127.0.0.1", common.PORT, timeout=15)
        conn.request("POST", "/api/auth/login", json.dumps({"email": email, "password": pw}),
                     {"Content-Type": "application/json"})
        r = conn.getresponse()
        r.read()
        cookie = r.getheader("Set-Cookie")
        conn.close()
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
            self.assertEqual(c.login(payload, payload)[0], 401)
        registered_login()  # tables survive

    def test_lockout_after_repeated_failures(self):
        c = Client()
        email, pw, _, _ = register(c)
        for _ in range(5):
            self.assertEqual(c.login(email, "Wrong12345")[0], 401)
        st, js = c.login(email, pw)  # correct password, but locked
        self.assertEqual(st, 429)
        self.assertEqual(js["error"]["code"], "RATE_LIMITED")
        self.assertGreaterEqual(int(c.header("Retry-After")), 1)

    def test_profile_update_and_validation(self):
        c, email, pw, user = registered_login()
        st, js = c.put("/api/customer/profile", {"fullName": "New Name", "phone": "+91 91234-56789"})
        self.assertEqual(st, 200)
        self.assertEqual(js["data"]["user"]["fullName"], "New Name")
        self.assertEqual(js["data"]["user"]["phone"], "+919123456789")
        self.assertEqual(c.put("/api/customer/profile", {"fullName": "<b>x</b>"})[0], 400)
        self.assertEqual(c.put("/api/customer/profile", {"fullName": "Ok Name"}, csrf=False)[0], 403)
        self.assertEqual(c.get("/api/customer/profile")[1]["data"]["user"]["fullName"], "New Name")

    def test_change_password_revokes_other_sessions(self):
        c1, email, pw, _ = registered_login()
        c2 = Client()
        self.assertEqual(c2.login(email, pw)[0], 200)
        bad = {"currentPassword": "Nope12345", "newPassword": "Fresh12345"}
        self.assertEqual(c1.post("/api/customer/change-password", bad)[0], 400)
        self.assertEqual(c1.post("/api/customer/change-password", {"currentPassword": pw, "newPassword": "weak"})[0], 400)
        self.assertEqual(c1.post("/api/customer/change-password", {"currentPassword": pw, "newPassword": "Fresh12345"})[0], 200)
        self.assertEqual(c1.get("/api/auth/me")[0], 200)  # this device stays signed in
        self.assertEqual(c2.get("/api/auth/me")[0], 401)  # the other is signed out
        c3 = Client()
        self.assertEqual(c3.login(email, pw)[0], 401)
        self.assertEqual(c3.login(email, "Fresh12345")[0], 200)

    def test_security_headers_present(self):
        c = Client()
        c.get("/api/health")
        self.assertEqual(c.header("X-Content-Type-Options"), "nosniff")
        self.assertEqual(c.header("X-Frame-Options"), "DENY")
        self.assertIn("frame-ancestors 'none'", c.header("Content-Security-Policy"))
        conn = http.client.HTTPConnection("127.0.0.1", common.PORT, timeout=5)
        conn.request("GET", "/")
        r = conn.getresponse()
        r.read()
        conn.close()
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
    unittest.main()

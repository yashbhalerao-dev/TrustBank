"""Shared fixtures for the end-to-end API tests.

A real `trustbank` server process is started once (throw-away database, seeded admin) and a
cookie-aware JSON client talks to it exactly like the browser frontend does.

Run directly:  TRUSTBANK_BIN=build/trustbank TRUSTBANK_ROOT=. python3 -m unittest discover -v -s tests/integration
"""
import atexit
import http.client
import json
import os
import shutil
import subprocess
import tempfile
import time
import uuid

ROOT = os.path.abspath(os.environ.get("TRUSTBANK_ROOT", os.path.join(os.path.dirname(__file__), "..", "..")))
BIN = os.path.abspath(os.environ.get("TRUSTBANK_BIN", os.path.join(ROOT, "build", "trustbank")))
PORT = int(os.environ.get("INTEGRATION_PORT", "18097"))
ADMIN_EMAIL, ADMIN_PASSWORD = "admin@trustbank.test", "AdminPass123"
_state = {}


def ensure_server():
    """Starts the server once per test run (idempotent, stopped automatically at exit)."""
    if "proc" in _state:
        return
    tmp = tempfile.mkdtemp(prefix="tb_it_")
    env = dict(os.environ, TRUSTBANK_PORT=str(PORT), TRUSTBANK_DB_PATH=os.path.join(tmp, "it.db"),
               TRUSTBANK_FRONTEND_DIR=os.path.join(ROOT, "frontend"),
               TRUSTBANK_SEED_ADMIN_EMAIL=ADMIN_EMAIL, TRUSTBANK_SEED_ADMIN_PASSWORD=ADMIN_PASSWORD)
    env.setdefault("TRUSTBANK_RATE_LIMIT_SCALE", "1000")  # per-IP limits only; per-account lockout unchanged
    log = open(os.path.join(tmp, "server.log"), "w")
    proc = subprocess.Popen([BIN], cwd=tmp, env=env, stdout=log, stderr=subprocess.STDOUT)
    _state.update(proc=proc, tmp=tmp)
    atexit.register(_stop)
    for _ in range(150):
        try:
            c = http.client.HTTPConnection("127.0.0.1", PORT, timeout=1)
            c.request("GET", "/api/health")
            ok = c.getresponse().status == 200
            c.close()
            if ok:
                return
        except OSError:
            time.sleep(0.1)
    raise RuntimeError("server did not start; log: " + os.path.join(tmp, "server.log"))


def _stop():
    proc = _state.pop("proc", None)
    if proc:
        proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
    shutil.rmtree(_state.pop("tmp", ""), ignore_errors=True)


class Client:
    """Cookie-aware JSON client that adds the CSRF header like the real frontend does."""

    def __init__(self):
        self.cookie = None
        self.csrf = None
        self.last = None  # last http.client.HTTPResponse (headers only; body already read)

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
        self.last = r
        self.last_text = text
        sc = r.getheader("Set-Cookie")
        if sc:
            pair = sc.split(";")[0]
            self.cookie = None if pair.endswith("=") else pair
        conn.close()
        try:
            js = json.loads(text)
        except ValueError:
            js = None
        return r.status, js

    def header(self, name):
        return self.last.getheader(name)

    def get(self, path, **kw):
        return self.call("GET", path, **kw)

    def post(self, path, body=None, **kw):
        return self.call("POST", path, body, **kw)

    def put(self, path, body=None, **kw):
        return self.call("PUT", path, body, **kw)

    def patch(self, path, body=None, **kw):
        return self.call("PATCH", path, body, **kw)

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
    """Registers a fresh customer and logs in. Returns (client, email, password, user_json)."""
    client = client or Client()
    email, pw, st, js = register(client, **kw)
    assert st == 201, (st, js)
    st, js = client.login(email, pw)
    assert st == 200, (st, js)
    return client, email, pw, js["data"]["user"]


def admin_login():
    c = Client()
    st, js = c.login(ADMIN_EMAIL, ADMIN_PASSWORD, path="/api/admin/login")
    assert st == 200, (st, js)
    return c

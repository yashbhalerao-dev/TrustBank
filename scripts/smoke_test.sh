#!/usr/bin/env bash
# HTTP smoke test. Usage: smoke_test.sh <path-to-trustbank-binary> <repo-root>
set -u
BIN="$1"; ROOT="$2"
PORT="${SMOKE_PORT:-18099}"
TMP="$(mktemp -d)"
export TRUSTBANK_PORT="$PORT" TRUSTBANK_DB_PATH="$TMP/smoke.db" TRUSTBANK_FRONTEND_DIR="$ROOT/frontend"
cd "$TMP"
"$BIN" >"$TMP/server.log" 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; rm -rf "$TMP"' EXIT
for _ in $(seq 1 50); do curl -s "http://localhost:$PORT/api/health" >/dev/null && break; sleep 0.1; done

fail=0
check() { # name expected actual
  if [ "$2" = "$3" ]; then echo "PASS $1"; else echo "FAIL $1 (expected '$2', got '$3')"; fail=1; fi
}
base="http://localhost:$PORT"
check "health 200"            200 "$(curl -s -o /dev/null -w '%{http_code}' $base/api/health)"
check "health json status ok" ok  "$(curl -s $base/api/health | python3 -c 'import sys,json;print(json.load(sys.stdin)["data"]["status"])')"
check "health db connected"   True "$(curl -s $base/api/health | python3 -c 'import sys,json;print(json.load(sys.stdin)["data"]["database"]["connected"])')"
check "schema initialised"    1 "$(curl -s $base/api/health | python3 -c 'import sys,json;print(json.load(sys.stdin)["data"]["database"]["schema_version"])')"
check "index.html 200"        200 "$(curl -s -o /dev/null -w '%{http_code}' $base/)"
check "index content-type"    "text/html; charset=utf-8" "$(curl -s -o /dev/null -w '%{content_type}' $base/)"
check "unknown file 404"      404 "$(curl -s -o /dev/null -w '%{http_code}' $base/nope.html)"
check "unknown api JSON 404"  404 "$(curl -s -o /dev/null -w '%{http_code}' $base/api/nope)"
check "api 404 is json"       NOT_FOUND "$(curl -s $base/api/nope | python3 -c 'import sys,json;print(json.load(sys.stdin)["error"]["code"])')"
check "path traversal blocked" 404 "$(curl -s --path-as-is -o /dev/null -w '%{http_code}' $base/../CMakeLists.txt)"
check "encoded traversal blocked" 404 "$(curl -s --path-as-is -o /dev/null -w '%{http_code}' $base/%2e%2e/CMakeLists.txt)"
check "db file created"       yes "$([ -f "$TMP/smoke.db" ] && echo yes || echo no)"
exit $fail

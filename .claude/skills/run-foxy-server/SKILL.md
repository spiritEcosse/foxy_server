---
description: Launch and smoke-test the foxy_server C++ API server locally
---

# Run foxy_server

## Prerequisites

- PostgreSQL running with DB `foxy`, user `foxy`, on libpq's default unix socket (otherwise set `PGHOST`)
- Migrations applied: `atlas migrate apply --env local`. On a database without the schema the server does not start
- direnv set up and the variables in `~/.config/foxy_server/env`: `scripts/setup-direnv.sh`
- Debug binary built: `cmake --preset ninja-debug && cmake --build --preset ninja-debug`

## Check if already running

```bash
pgrep -a foxy_server
```

If already running on port 8080, skip to **Verify**.

## Run

Start in the background. The script loads the variables with `direnv exec`, so no export is needed:

```bash
scripts/run-server.sh debug &> /tmp/foxy_server.log &
SERVER_PID=$!
```

Wait for readiness:

```bash
for i in {1..20}; do
  curl -sf http://localhost:8080/api/v1/item > /dev/null && break
  sleep 0.5
done
```

## Verify

```bash
curl -s 'http://localhost:8080/api/v1/item?limit=3'
# → {"_page":null,"data":[...],"total":N}
```

## Stop

```bash
kill $SERVER_PID
# or if PID is lost:
pkill -f foxy_server
```

Logs are at `/tmp/foxy_server.log`.

## Environment

| Variable | Required | Notes |
|---|---|---|
| `PGHOST` | No | PostgreSQL host or socket directory, default is libpq's own socket |
| `FOXY_CLIENT` | Yes | Allowed CORS origin for the client app |
| `FOXY_ADMIN` | Yes | Allowed CORS origin for the admin app |
| `FOXY_GOOGLE_CLIENT_IDS` | Yes | Google OAuth client IDs of the storefront |
| `FOXY_GOOGLE_ADMIN_CLIENT_IDS` | Yes | Google OAuth client IDs of the admin application |
| `APP_CLOUD_NAME` | Yes | S3-compatible storage hostname |
| `APP_BUCKET_HOST` | Yes | S3 bucket host |

## Port

Always **8080**. Not configurable via env var — set in `src/main.cpp`.

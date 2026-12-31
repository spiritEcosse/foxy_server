#!/usr/bin/env bash
# Runs the server of the client end-to-end tests (preset ninja-e2e) against the foxy_e2e database.
# It does not load .envrc: nothing of the development setup or its secrets reaches this server.
#
# FOXY_TEST_TOKENINFO_HOST  the fake tokeninfo, loopback only (required)
# FOXY_TEST_PORT            default 8090
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
server=build/e2e/foxy_server

if [[ ! -x "$server" ]]; then
    echo "$server is not built: cmake --preset ninja-e2e && cmake --build --preset ninja-e2e" >&2
    exit 1
fi
: "${FOXY_TEST_TOKENINFO_HOST:?set it to the fake tokeninfo, for example http://127.0.0.1:9099}"
export FOXY_TEST_TOKENINFO_HOST

export PG_DB=foxy_e2e
export PG_USER="${PG_USER:-$(id -un)}"
export FOXY_CLIENT=http://localhost:5175
export FOXY_ADMIN=http://localhost:5176
export FOXY_GOOGLE_CLIENT_IDS=e2e-client
export FOXY_GOOGLE_ADMIN_CLIENT_IDS=e2e-admin-client
export APP_CLOUD_NAME=e2e.invalid
export APP_BUCKET_HOST=e2e

exec "$server"

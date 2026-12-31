#!/usr/bin/env bash
# Runs a built foxy_server with the variables from .envrc. Use it where the
# direnv hook does not run: `ssh <host> <command>`, agent shells, scripts.
#
# Usage: run-server.sh [debug|release|prod]    (default: debug)
set -euo pipefail

preset="${1:-debug}"
cd "$(dirname "${BASH_SOURCE[0]}")/.."
server="build/$preset/foxy_server"

if [[ ! -x "$server" ]]; then
    echo "$server is not built: cmake --preset ninja-$preset && cmake --build --preset ninja-$preset" >&2
    exit 1
fi
if ! command -v direnv >/dev/null; then
    echo "direnv is not installed: run scripts/setup-direnv.sh" >&2
    exit 1
fi

exec direnv exec . "$server"

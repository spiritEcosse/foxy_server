#!/usr/bin/env bash
# Build one test preset inside the build image and run it against a throwaway PostgreSQL.
# Used by CI; runs the same way on a developer machine with Docker.
set -euo pipefail

preset=${1:?usage: ci-test.sh <preset> <build-image>}
image=${2:?usage: ci-test.sh <preset> <build-image>}
name="foxy-test-pg-${preset}-$$"

cleanup() {
    docker rm -f "$name" >/dev/null 2>&1 || true
    docker volume rm "$name" >/dev/null 2>&1 || true
}
trap cleanup EXIT

# The server connects over the unix socket only, so the socket directory is shared through a volume.
docker run -d --name "$name" -v "$name":/var/run/postgresql \
    -e POSTGRES_HOST_AUTH_METHOD=trust -e POSTGRES_USER=foxy -e POSTGRES_DB=foxy_tests \
    postgres:17 >/dev/null
# The temporary server used during initialisation listens on the socket only, so ask over TCP.
for _ in $(seq 60); do
    docker exec "$name" pg_isready -q -h 127.0.0.1 -U foxy -d foxy_tests && break
    sleep 1
done

# seccomp and SYS_PTRACE: ThreadSanitizer and LeakSanitizer need them inside a container.
docker run --rm --user "$(id -u):$(id -g)" \
    --security-opt seccomp=unconfined --cap-add SYS_PTRACE \
    -e HOME=/tmp -e CCACHE_DIR=/src/.cache/ccache -e PG_USER=foxy \
    -v "$PWD":/src -w /src -v "$name":/var/run/postgresql \
    "$image" \
    bash -c 'cmake --preset "$1" && cmake --build --preset "$1" && ctest --preset "$1"' _ "$preset"

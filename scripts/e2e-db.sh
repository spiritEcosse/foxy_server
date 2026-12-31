#!/usr/bin/env bash
# Drops and recreates the database of the client end-to-end tests from migrations/, then applies the seed files.
# Run it from any directory; a running e2e server is disconnected and reconnects.
#
# Usage: e2e-db.sh [seed.sql ...]
set -euo pipefail

# Fixed on purpose: this script drops the database, and `foxy` holds real data.
db=foxy_e2e
user="${PG_USER:-$(id -un)}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# atlas does not use libpq, so name the socket directory for both (as atlas.hcl does).
if [[ -z "${PGHOST:-}" ]]; then
    PGHOST=/tmp
    [[ -S /var/run/postgresql/.s.PGSQL.5432 ]] && PGHOST=/var/run/postgresql
fi
export PGHOST

dropdb -U "$user" --if-exists --force "$db"
createdb -U "$user" "$db"
atlas migrate apply --url "postgres://$user@/$db?host=$PGHOST&sslmode=disable" --dir "file://$root/migrations"
for seed in "$@"; do
    psql -U "$user" -d "$db" -v ON_ERROR_STOP=1 -q -f "$seed"
done
echo "$db is ready"

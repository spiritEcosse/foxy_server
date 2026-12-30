# atlas does not use libpq, so pick the host here: PGHOST, else the socket directory of a Debian PostgreSQL if a server
# listens there, else /tmp, where Homebrew PostgreSQL listens.
data "external" "pg_host" {
  program = [
    "sh", "-c",
    "if [ -n \"$PGHOST\" ]; then printf %s \"$PGHOST\"; elif [ -S /var/run/postgresql/.s.PGSQL.5432 ]; then printf %s /var/run/postgresql; else printf %s /tmp; fi",
  ]
}

env {
  name = atlas.env
  url  = "postgres://foxy@/foxy?host=${data.external.pg_host}&sslmode=disable"
  migration {
    dir = "file://migrations"
  }
}

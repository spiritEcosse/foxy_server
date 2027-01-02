#pragma once
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <fmt/format.h>
#include <libpq-fe.h>
#include "utils/config.h"

namespace api::v1 {
    // Throws on a database without the schema, where every request would answer 500. A database that cannot be asked
    // passes: the client of the server keeps reconnecting until PostgreSQL is there.
    inline void requireSchema(const std::string &host, const std::string &db, const std::string &user) {
        // libpq ignores an empty value, so an empty host leaves the socket to it.
        const std::array<const char *, 6> keywords{"host", "port", "dbname", "user", "connect_timeout", nullptr};
        const std::array<const char *, 6> values{host.c_str(), "5432", db.c_str(), user.c_str(), "5", nullptr};
        const std::unique_ptr<PGconn, decltype(&PQfinish)> conn(PQconnectdbParams(keywords.data(), values.data(), 0),
                                                                &PQfinish);
        if(PQstatus(conn.get()) != CONNECTION_OK)
            return;

        // "item" comes with the first migration.
        const std::unique_ptr<PGresult, decltype(&PQclear)> missing(
            PQexec(conn.get(), "SELECT to_regclass('item') IS NULL"),
            &PQclear);
        if(PQresultStatus(missing.get()) == PGRES_TUPLES_OK && std::string_view(PQgetvalue(missing.get(), 0, 0)) == "t")
            throw ConfigError(fmt::format("Database \"{}\" has no schema: table \"item\" is missing. Apply the "
                                          "migrations first, locally with: atlas migrate apply --env local",
                                          db));
    }
}  // namespace api::v1

#pragma once
#include <cstdlib>
#include <string>
#include <gtest/gtest.h>
#include "utils/config.h"
#include "utils/db/SchemaCheck.h"

namespace {
    // The database and role tests/main.cpp connects with.
    std::string schemaTestDb() {
        return api::v1::getEnv("PG_DB", "foxy_tests");
    }

    std::string schemaTestUser() {
        return api::v1::getEnv("PG_USER", std::getenv("USER"));
    }
}  // namespace

TEST(SchemaCheckTest, AcceptsAMigratedDatabase) {
    EXPECT_NO_THROW(api::v1::requireSchema(api::v1::getPgHost(), schemaTestDb(), schemaTestUser()));
}

TEST(SchemaCheckTest, ReportsADatabaseWithoutMigrations) {
    try {
        // The maintenance database of every cluster holds none of the tables of the application.
        api::v1::requireSchema(api::v1::getPgHost(), "postgres", schemaTestUser());
        FAIL() << "no error for a database without the schema";
    } catch(const api::v1::ConfigError &e) {
        const std::string message = e.what();
        EXPECT_NE(message.find("\"postgres\""), std::string::npos) << message;
        EXPECT_NE(message.find("atlas migrate apply --env local"), std::string::npos) << message;
    }
}

// A server started before PostgreSQL keeps reconnecting, so the check must not stop it.
TEST(SchemaCheckTest, LeavesAnUnreachableDatabaseToTheClient) {
    EXPECT_NO_THROW(api::v1::requireSchema("/nonexistent", schemaTestDb(), schemaTestUser()));
}

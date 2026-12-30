#pragma once
#include <cstdlib>
#include <optional>
#include <string>
#include <gtest/gtest.h>
#include "utils/config.h"

// Restores PGHOST, which the rest of the run and its psql calls depend on.
class PgHostTest : public ::testing::Test {
    std::optional<std::string> saved;

protected:
    void SetUp() override {
        if(const char *value = std::getenv("PGHOST"); value)
            saved = value;
    }

    void TearDown() override {
        if(saved)
            setenv("PGHOST", saved->c_str(), 1);
        else
            unsetenv("PGHOST");
    }
};

TEST_F(PgHostTest, LeavesTheSocketToLibpqWhenPgHostIsUnset) {
    unsetenv("PGHOST");
    EXPECT_EQ(api::v1::getPgHost(), "");
}

TEST_F(PgHostTest, ReadsPgHost) {
    setenv("PGHOST", "/pgsock", 1);
    EXPECT_EQ(api::v1::getPgHost(), "/pgsock");
}

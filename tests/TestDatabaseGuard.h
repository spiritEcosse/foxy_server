#pragma once
#include <gtest/gtest.h>
#include <fmt/format.h>

#include <stdexcept>
#include <string>

struct DbSetupError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

// The test setup drops the schema of the database it is given, and `foxy` is both the local and the production one.
inline std::string requireTestDatabase(std::string name) {
    if(!name.starts_with("foxy_tests"))
        throw DbSetupError(
            fmt::format("refusing to drop the schema of '{}': PG_DB must start with 'foxy_tests'", name));
    return name;
}

TEST(TestDatabaseGuardTest, AcceptsTestDatabases) {
    EXPECT_EQ(requireTestDatabase("foxy_tests"), "foxy_tests");
    EXPECT_EQ(requireTestDatabase("foxy_tests_194-guard"), "foxy_tests_194-guard");
}

TEST(TestDatabaseGuardTest, RefusesOtherDatabases) {
    for(const auto *name: {"foxy", "foxy_dev", "foxy_e2e", "postgres", "my_foxy_tests", ""}) {
        EXPECT_THROW(requireTestDatabase(name), DbSetupError) << "name: '" << name << "'";
    }
}

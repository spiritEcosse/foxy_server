#pragma once

#include <cstdlib>
#include <optional>
#include <string>
#include <gtest/gtest.h>
#include "utils/config.h"
#include "utils/testAuth.h"

// Sets the variables of a test build and puts back what was there.
class FakeAuthTest : public ::testing::Test {
    static constexpr auto hostVariable = "FOXY_TEST_TOKENINFO_HOST";
    static constexpr auto portVariable = "FOXY_TEST_PORT";
    std::optional<std::string> savedHost;
    std::optional<std::string> savedPort;

    static std::optional<std::string> take(const char *name) {
        std::optional<std::string> saved;
        if(const char *value = std::getenv(name); value)
            saved = value;
        unsetenv(name);
        return saved;
    }

    static void restore(const char *name, const std::optional<std::string> &saved) {
        if(saved)
            setenv(name, saved->c_str(), 1);
        else
            unsetenv(name);
    }

protected:
    static constexpr auto google = "https://oauth2.googleapis.com";

    static void useHost(const char *value) {
        setenv(hostVariable, value, 1);
    }

    static void usePort(const char *value) {
        setenv(portVariable, value, 1);
    }

    void SetUp() override {
        savedHost = take(hostVariable);
        savedPort = take(portVariable);
    }

    void TearDown() override {
        restore(hostVariable, savedHost);
        restore(portVariable, savedPort);
    }
};

TEST_F(FakeAuthTest, AcceptsAPortOnALoopbackAddress) {
    for(const auto *const url: {"http://127.0.0.1:9099", "http://localhost:1", "http://[::1]:65535"}) {
        EXPECT_TRUE(api::utils::test_auth::isLoopbackHttpUrl(url)) << url;
    }
}

TEST_F(FakeAuthTest, RejectsEveryOtherAddress) {
    for(const auto *const url: {"",
                                "http://127.0.0.1",
                                "http://127.0.0.1:",
                                "http://127.0.0.1:0",
                                "http://127.0.0.1:65536",
                                "http://127.0.0.1:9099/",
                                "http://127.0.0.1:9099@example.com",  // NOSONAR: a rejected input, not a password
                                "http://127.0.0.1.example.com:9099",
                                "http://localhost.example.com:9099",
                                "http://10.0.0.1:9099",  // NOSONAR: a rejected input, never contacted
                                "https://127.0.0.1:9099",
                                "127.0.0.1:9099"}) {
        EXPECT_FALSE(api::utils::test_auth::isLoopbackHttpUrl(url)) << url;
    }
}

TEST_F(FakeAuthTest, AsksGoogleWhenNoFakeIsNamed) {
    EXPECT_EQ(api::utils::test_auth::tokenInfoHost(google), google);
}

#ifdef FOXY_TEST_AUTH

TEST_F(FakeAuthTest, TestBuildAsksTheNamedFake) {
    useHost("http://127.0.0.1:9099");
    EXPECT_EQ(api::utils::test_auth::tokenInfoHost(google), "http://127.0.0.1:9099");
}

TEST_F(FakeAuthTest, TestBuildRefusesAFakeElsewhere) {
    useHost("http://example.com:9099");
    EXPECT_THROW(static_cast<void>(api::utils::test_auth::tokenInfoHost(google)), api::v1::ConfigError);
}

TEST_F(FakeAuthTest, TestBuildListensOn8090UnlessToldOtherwise) {
    EXPECT_EQ(api::utils::test_auth::port(), 8090);
    usePort("9100");
    EXPECT_EQ(api::utils::test_auth::port(), 9100);
}

TEST_F(FakeAuthTest, TestBuildRefusesABrokenPort) {
    for(const auto *const value: {"0", "65536", "80a", "-1"}) {
        usePort(value);
        EXPECT_THROW(static_cast<void>(api::utils::test_auth::port()), api::v1::ConfigError) << value;
    }
}

#else

TEST_F(FakeAuthTest, OrdinaryBuildIgnoresTheFake) {
    useHost("http://127.0.0.1:9099");
    EXPECT_EQ(api::utils::test_auth::tokenInfoHost(google), google);
}

#endif

#pragma once

#include "drogon/drogon.h"
#include "drogon/HttpClient.h"
#include "BaseTestClass.h"
#include "utils/config.h"
#include <gtest/gtest.h>
#include <gtest/gtest-spi.h>
#include <chrono>
#include <future>

class CorsTest : public ::testing::Test {
public:
    void SetUp() override {
        foxyClient = api::v1::getEnv("FOXY_CLIENT", "http://localhost:5173");
        client = drogon::HttpClient::newHttpClient(testServerUrl());
    }

    void sendAndCheck(drogon::HttpMethod method,
                      const std::string &origin,
                      drogon::HttpStatusCode expectedStatus,
                      bool expectCorsHeader,
                      bool expectPreflightHeaders = false) {
        auto req = drogon::HttpRequest::newHttpRequest();
        req->setMethod(method);
        req->setPath("/api/v1/does-not-exist");
        req->addHeader("Origin", origin);

        // The callback only hands the reply over. Assertions run on the test thread: an ASSERT inside the callback
        // would return early, leaving the test waiting for a reply that never comes.
        using Reply = std::pair<drogon::ReqResult, drogon::HttpResponsePtr>;
        auto promise = std::make_shared<std::promise<Reply>>();
        auto future = promise->get_future();

        client->sendRequest(
            req,
            [promise](drogon::ReqResult result, const drogon::HttpResponsePtr &resp) {
                promise->set_value({result, resp});
            },
            kRequestTimeout.count());

        const auto [result, resp] = future.get();

        ASSERT_EQ(result, drogon::ReqResult::Ok);
        EXPECT_EQ(resp->getStatusCode(), expectedStatus);
        if(expectCorsHeader) {
            EXPECT_EQ(resp->getHeader("Access-Control-Allow-Origin"), foxyClient);
        } else {
            EXPECT_TRUE(resp->getHeader("Access-Control-Allow-Origin").empty());
        }
        if(expectPreflightHeaders) {
            EXPECT_FALSE(resp->getHeader("Access-Control-Allow-Methods").empty());
            EXPECT_FALSE(resp->getHeader("Access-Control-Allow-Headers").empty());
        }
    }

    static constexpr std::chrono::seconds kRequestTimeout{10};
    std::string foxyClient;
    drogon::HttpClientPtr client;
};

TEST_F(CorsTest, NotFoundPostHasCorsHeader) {
    sendAndCheck(drogon::Post, foxyClient, drogon::k404NotFound, true);
}

TEST_F(CorsTest, OptionsPreflightNotFoundReturns204WithCorsHeaders) {
    sendAndCheck(drogon::Options, foxyClient, drogon::k204NoContent, true, true);
}

TEST_F(CorsTest, UnknownOriginGetsNoCorsHeader) {
    sendAndCheck(drogon::Post, "http://evil.example.com", drogon::k404NotFound, false);
}

TEST_F(CorsTest, UnreachableServerFailsInsteadOfHanging) {
    client = drogon::HttpClient::newHttpClient("http://127.0.0.1:1");
    testing::TestPartResultArray failures;
    {
        testing::ScopedFakeTestPartResultReporter reporter{
            testing::ScopedFakeTestPartResultReporter::INTERCEPT_ALL_THREADS,
            &failures};
        sendAndCheck(drogon::Post, foxyClient, drogon::k404NotFound, true);
    }
    ASSERT_EQ(failures.size(), 1);
    EXPECT_TRUE(failures.GetTestPartResult(0).fatally_failed());
}

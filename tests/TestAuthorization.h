#pragma once

#include "drogon/drogon.h"
#include "drogon/HttpClient.h"
#include "utils/jwt/JWT.h"
#include <fmt/format.h>
#include <gtest/gtest.h>
#include <future>
#include <regex>

class AuthorizationTest : public ::testing::Test {
public:
    static void SetUpTestSuite() {
        api::utils::jwt::JWT::setTokenInfoFetcher([](const std::string &url) {
            // "storefront-token" belongs to an administrator, "shopper-token" to an ordinary user;
            // both are issued to the storefront, the other tokens to the admin application.
            const bool admin = url.ends_with("=admin-token") || url.ends_with("=storefront-token");
            const bool storefront = url.ends_with("=storefront-token") || url.ends_with("=shopper-token");
            const auto *const audience = url.ends_with("=foreign-token") ? "someone-else"
                                         : storefront                    ? "test-client"
                                                                         : "test-admin-client";
            const auto *const verified = url.ends_with("=unverified-token") ? "false" : "true";
            cpr::Response response;
            response.status_code = 200;
            response.text = fmt::format(R"({{"aud":"{}","email":"{}","email_verified":"{}"}})",
                                        audience,
                                        url.ends_with("=stranger-token") ? "stranger@example.com"
                                        : admin                          ? "user1@example.com"
                                                                         : "user2@example.com",
                                        verified);
            return response;
        });
    }

    void TearDown() override {
        // Release the client on its own loop: destroying it here races with the connection teardown.
        std::promise<void> released;
        drogon::app().getLoop()->queueInLoop([this, &released]() {
            client.reset();
            released.set_value();
        });
        released.get_future().get();
    }

    void SetUp() override {
        client = drogon::HttpClient::newHttpClient("http://127.0.0.1:18080");
        std::promise<void> promise;
        drogon::app().getLoop()->queueInLoop([&promise]() {
            drogon::app().getFastDbClient("default")->execSqlAsync(
                R"(UPDATE "user" SET is_admin = (email = 'user1@example.com'))",
                [&promise](const drogon::orm::Result &) {
                    promise.set_value();
                },
                [&promise](const drogon::orm::DrogonDbException &e) {
                    promise.set_exception(std::make_exception_ptr(std::runtime_error(e.base().what())));
                });
        });
        promise.get_future().get();
    }

    drogon::HttpStatusCode send(const drogon::HttpMethod method, const std::string &path, const std::string &token) {
        const auto req = drogon::HttpRequest::newHttpRequest();
        req->setMethod(method);
        req->setPath(path);
        if(!token.empty())
            req->addHeader("Authorization", "Bearer " + token);
        const auto [result, resp] = client->sendRequest(req, 10);
        EXPECT_EQ(result, drogon::ReqResult::Ok) << path;
        return resp ? resp->getStatusCode() : drogon::kUnknown;
    }

    // Every registered admin route, except the two that are called without a token.
    void forEachAdminRoute(const std::string &token, const drogon::HttpStatusCode expected) {
        const std::regex placeholder(R"(\{[^}]*\}|\(\[\^/\]\*\))");
        int checked = 0;
        for(const auto &[pattern, method, description]: drogon::app().getHandlersInfo()) {
            if(!pattern.contains("/admin") || method == drogon::Options || pattern.contains("google_login") ||
               pattern.contains("oauth/callback") || pattern.contains("admin/publish"))
                continue;
            const auto path = std::regex_replace(pattern, placeholder, "1");
            EXPECT_EQ(send(method, path, token), expected) << method << " " << path;
            ++checked;
        }
        EXPECT_GT(checked, 40);
    }

    drogon::HttpClientPtr client;
};

TEST_F(AuthorizationTest, AdminRoutesRejectMissingToken) {
    forEachAdminRoute("", drogon::k401Unauthorized);
}

TEST_F(AuthorizationTest, AdminRoutesRejectNonAdmin) {
    forEachAdminRoute("user-token", drogon::k403Forbidden);
}

TEST_F(AuthorizationTest, AdminRoutesRejectTokenForAnotherApplication) {
    forEachAdminRoute("foreign-token", drogon::k401Unauthorized);
}

TEST_F(AuthorizationTest, UnverifiedEmailIsRejected) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/country/admin", "unverified-token"), drogon::k401Unauthorized);
}

TEST_F(AuthorizationTest, AdminIsAllowed) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/country/admin", "admin-token"), drogon::k200OK);
}

TEST_F(AuthorizationTest, UserRouteAcceptsNonAdmin) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/address", "user-token"), drogon::k200OK);
}

TEST_F(AuthorizationTest, AdminRoutesRejectStorefrontTokenOfAdministrator) {
    forEachAdminRoute("storefront-token", drogon::k403Forbidden);
}

TEST_F(AuthorizationTest, UserRouteAcceptsStorefrontToken) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/address", "shopper-token"), drogon::k200OK);
}

TEST_F(AuthorizationTest, AdminLoginRejectsStorefrontToken) {
    const auto req = drogon::HttpRequest::newHttpJsonRequest([] {
        Json::Value body;
        body["credentials"] = "storefront-token";
        return body;
    }());
    req->setMethod(drogon::Post);
    req->setPath("/api/v1/auth/admin/google_login");
    const auto [result, resp] = client->sendRequest(req, 10);
    ASSERT_EQ(result, drogon::ReqResult::Ok);
    EXPECT_EQ(resp->getStatusCode(), drogon::k403Forbidden);
}

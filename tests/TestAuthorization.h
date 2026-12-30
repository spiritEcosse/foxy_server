#pragma once

#include "BaseTestClass.h"
#include "drogon/drogon.h"
#include "drogon/HttpClient.h"
#include "utils/jwt/JWT.h"
#include <fmt/format.h>
#include <gtest/gtest.h>
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <array>
#include <future>
#include <regex>

class AuthorizationTest : public ::testing::Test {
public:
    static void SetUpTestSuite() {
        api::utils::jwt::JWT::setTokenInfoFetcher([](const std::string &token, auto done) {
            // "slow-token" is answered only when the test calls heldAnswer.
            if(token == "slow-token") {
                auto *const loop = trantor::EventLoop::getEventLoopOfCurrentThread();
                heldAnswer = [loop, done] {
                    loop->queueInLoop([done] {
                        done(googleAnswer("shopper-token"));
                    });
                };
                return held.set_value();
            }
            done(googleAnswer(token));
        });
    }

    static cpr::Response googleAnswer(const std::string &token) {
        cpr::Response response;
        if(token == "unreachable-token")
            return response;
        // "storefront-token" belongs to an administrator, "shopper-token" to an ordinary user and
        // "stranger-token" to nobody; they are issued to the storefront, the others to the admin application.
        const bool admin = token == "admin-token" || token == "storefront-token";
        const bool storefront = token == "storefront-token" || token == "shopper-token" || token == "stranger-token";
        const auto *const audience = token == "foreign-token" ? "someone-else"
                                     : storefront             ? "test-client"
                                                              : "test-admin-client";
        const auto *const verified = token == "unverified-token" ? "false" : "true";
        response.status_code = 200;
        response.text = fmt::format(R"({{"aud":"{}","email":"{}","email_verified":"{}"}})",
                                    audience,
                                    token == "stranger-token" ? "stranger@example.com"
                                    : admin                   ? "user1@example.com"
                                                              : "user2@example.com",
                                    verified);
        return response;
    }

    static inline std::promise<void> held;
    static inline std::function<void()> heldAnswer;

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
        client = drogon::HttpClient::newHttpClient(testServerUrl());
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

    // Every registered route outside the admin ones that asks for a token.
    void forEachStorefrontRoute(const std::string &token, const drogon::HttpStatusCode expected) {
        const std::regex placeholder(R"(\{[^}]*\}|\(\[\^/\]\*\))");
        int checked = 0;
        for(const auto &[pattern, method, description]: drogon::app().getHandlersInfo()) {
            if(pattern.contains("/admin") || method == drogon::Options || pattern.contains("google_login"))
                continue;
            const auto path = std::regex_replace(pattern, placeholder, "1");
            if(send(method, path, "foreign-token") != drogon::k401Unauthorized)
                continue;
            EXPECT_EQ(send(method, path, token), expected) << method << " " << path;
            ++checked;
        }
        EXPECT_GE(checked, 15);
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

TEST_F(AuthorizationTest, StorefrontRoutesRejectAdminApplicationToken) {
    forEachStorefrontRoute("admin-token", drogon::k403Forbidden);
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

TEST_F(AuthorizationTest, StorefrontLoginRejectsAdminApplicationToken) {
    const auto req = drogon::HttpRequest::newHttpJsonRequest([] {
        Json::Value body;
        body["credentials"] = "admin-token";
        return body;
    }());
    req->setMethod(drogon::Post);
    req->setPath("/api/v1/auth/google_login");
    const auto [result, resp] = client->sendRequest(req, 10);
    ASSERT_EQ(result, drogon::ReqResult::Ok);
    EXPECT_EQ(resp->getStatusCode(), drogon::k403Forbidden);
}

TEST_F(AuthorizationTest, SlowGoogleDoesNotBlockOtherRequests) {
    held = {};
    auto other = drogon::HttpClient::newHttpClient(testServerUrl(), drogon::app().getLoop());
    const auto slow = drogon::HttpRequest::newHttpRequest();
    slow->setPath("/api/v1/address");
    slow->addHeader("Authorization", "Bearer slow-token");
    std::promise<drogon::HttpStatusCode> answered;
    other->sendRequest(slow, [&answered](drogon::ReqResult, const drogon::HttpResponsePtr &resp) {
        answered.set_value(resp ? resp->getStatusCode() : drogon::kUnknown);
    });
    ASSERT_EQ(held.get_future().wait_for(std::chrono::seconds(5)), std::future_status::ready);

    EXPECT_EQ(send(drogon::Get, "/api/v1/address", "shopper-token"), drogon::k200OK);

    heldAnswer();
    EXPECT_EQ(answered.get_future().get(), drogon::k200OK);
    // Released on its own loop, as in TearDown.
    std::promise<void> released;
    drogon::app().getLoop()->queueInLoop([&other, &released]() {
        other.reset();
        released.set_value();
    });
    released.get_future().get();
}

TEST_F(AuthorizationTest, UnreachableGoogleIsNotReportedAsBadToken) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/address", "unreachable-token"), drogon::k503ServiceUnavailable);
}

// The real fetcher, against a local socket that stands in for Google.
class TokenInfoFetcherTest : public ::testing::Test {
public:
    void SetUp() override {
        listener = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t length = sizeof(address);
        ASSERT_EQ(bind(listener, reinterpret_cast<sockaddr *>(&address), length), 0);
        ASSERT_EQ(listen(listener, 1), 0);
        ASSERT_EQ(getsockname(listener, reinterpret_cast<sockaddr *>(&address), &length), 0);
        host = fmt::format("http://127.0.0.1:{}", ntohs(address.sin_port));
    }

    void TearDown() override {
        close(listener);
    }

    std::future<cpr::Response> fetch(const std::string &token, const double timeoutSeconds) {
        auto answer = std::make_shared<std::promise<cpr::Response>>();
        api::utils::jwt::JWT::httpTokenInfoFetcher(host, timeoutSeconds)(token,
                                                                         [answer](const cpr::Response &response) {
                                                                             answer->set_value(response);
                                                                         });
        return answer->get_future();
    }

    int listener = -1;
    std::string host;
};

TEST_F(TokenInfoFetcherTest, GivesUpOnSilentServer) {
    // The connection is accepted by the kernel, but nothing ever answers it.
    auto answer = fetch("any", 0.5);
    ASSERT_EQ(answer.wait_for(std::chrono::seconds(5)), std::future_status::ready);
    EXPECT_EQ(answer.get().status_code, 0);
}

TEST_F(TokenInfoFetcherTest, SendsEncodedTokenAndReturnsAnswer) {
    auto answer = fetch("a&b c", 5);
    pollfd incoming{listener, POLLIN, 0};
    ASSERT_EQ(poll(&incoming, 1, 5000), 1);
    const int connection = accept(listener, nullptr, nullptr);
    std::string received;
    std::array<char, 1024> buffer{};
    while(!received.contains("\r\n\r\n")) {
        const auto size = recv(connection, buffer.data(), buffer.size(), 0);
        ASSERT_GT(size, 0);
        received.append(buffer.data(), static_cast<size_t>(size));
    }
    EXPECT_TRUE(received.starts_with("GET /tokeninfo?id_token=a%26b%20c HTTP/1.1")) << received;
    const std::string_view reply = "HTTP/1.1 400 Bad Request\r\nContent-Length: 2\r\n\r\n{}";
    ::send(connection, reply.data(), reply.size(), 0);

    ASSERT_EQ(answer.wait_for(std::chrono::seconds(5)), std::future_status::ready);
    const auto response = answer.get();
    close(connection);
    EXPECT_EQ(response.status_code, 400);
    EXPECT_EQ(response.text, "{}");
}

#pragma once

#include "controllers/Item.h"

#include <future>
#include <gtest/gtest.h>
#include <map>
#include <string>

namespace {
    using StatusCallback = std::function<void(const drogon::HttpResponsePtr &)>;

    template<class Call>
    drogon::HttpStatusCode statusOf(const std::map<std::string, std::string> &parameters, Call call) {
        auto promise = std::make_shared<std::promise<drogon::HttpStatusCode>>();
        auto future = promise->get_future();
        drogon::app().getLoop()->queueInLoop([promise, parameters, call]() {
            const auto req = drogon::HttpRequest::newHttpRequest();
            for(const auto &[key, value]: parameters) {
                req->setParameter(key, value);
            }
            call(req, [promise](const drogon::HttpResponsePtr &resp) {
                promise->set_value(resp->getStatusCode());
            });
        });
        return future.get();
    }

    drogon::HttpStatusCode itemListStatus(const std::map<std::string, std::string> &parameters) {
        static const api::v1::Item controller;
        return statusOf(parameters, [](const drogon::HttpRequestPtr &req, StatusCallback callback) {
            controller.getList(req, std::move(callback));
        });
    }

    drogon::HttpStatusCode itemAdminStatus(const std::string &id) {
        static const api::v1::Item controller;
        return statusOf({}, [id](const drogon::HttpRequestPtr &req, StatusCallback callback) {
            controller.getOneAdmin(req, std::move(callback), std::string(id));
        });
    }
}

TEST(RequestParamsTest, ListAcceptsOutOfRangePagination) {
    EXPECT_EQ(itemListStatus({{"page", "0"}}), drogon::k200OK);
    EXPECT_EQ(itemListStatus({{"page", "-1"}}), drogon::k200OK);
    EXPECT_EQ(itemListStatus({{"limit", "-1"}}), drogon::k200OK);
    EXPECT_EQ(itemListStatus({{"page", "2147483647"}, {"limit", "2147483647"}}), drogon::k200OK);
}

TEST(RequestParamsTest, PathIdMustBeAWholePositiveNumber) {
    EXPECT_EQ(itemAdminStatus("1abc"), drogon::k404NotFound);
    EXPECT_EQ(itemAdminStatus("-1"), drogon::k404NotFound);
}

TEST(RequestParamsTest, DeleteIgnoresAPartlyNumericId) {
    static const api::v1::Item controller;
    const auto status = statusOf({}, [](const drogon::HttpRequestPtr &req, StatusCallback callback) {
        controller.deleteItem(req, std::move(callback), "1abc");
    });

    EXPECT_EQ(status, drogon::k404NotFound);
}

TEST(RequestParamsTest, ParseIdAcceptsOnlyPlainPositiveDigits) {
    EXPECT_EQ(parseId("42"), 42);
    for(const auto *const input: {"", "0", "-1", "+1", " 1", "1 ", "1.5", "1abc", "abc", "2147483648"}) {
        EXPECT_EQ(parseId(input), 0) << '"' << input << '"';
    }
}

TEST(RequestParamsTest, PaginationStaysInBounds) {
    EXPECT_EQ(parsePage("3"), 3);
    EXPECT_EQ(parsePage("0"), 1);
    EXPECT_EQ(parsePage("99999999999999999999"), 1);
    EXPECT_EQ(parseLimit("10", 25), 10);
    EXPECT_EQ(parseLimit("0", 25), 25);
    EXPECT_EQ(parseLimit("junk", 25), 25);
    EXPECT_EQ(parseLimit("101", 25), maxPageSize);
}

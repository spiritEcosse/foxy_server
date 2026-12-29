#pragma once

#include "controllers/Address.h"
#include "controllers/Order.h"
#include "controllers/ShippingProfile.h"
#include "controllers/User.h"
#include "TestOwnership.h"

#include <future>
#include <gtest/gtest.h>
#include <set>

namespace {
    using Parameters = std::vector<std::pair<std::string, std::string>>;
    using Callback = std::function<void(const drogon::HttpResponsePtr &)>;
    using Handler = std::function<void(const drogon::HttpRequestPtr &, Callback &&)>;

    template<class Controller>
    Handler listOf(const Controller &controller) {
        return [&controller](const auto &req, Callback &&callback) {
            controller.getList(req, std::move(callback));
        };
    }

    // Runs the handler after the statements in "setup", inside a transaction that is rolled back.
    drogon::HttpResponsePtr
    callList(const Handler &handler, const Parameters &parameters, const std::string &setup = "") {
        auto promise = std::make_shared<std::promise<drogon::HttpResponsePtr>>();
        auto future = promise->get_future();
        drogon::app().getLoop()->queueInLoop([&handler, &parameters, &setup, promise] {
            const auto dbClient = drogon::app().getFastDbClient("default");
            *dbClient << "BEGIN";
            if(!setup.empty())
                *dbClient << setup;
            const auto req = drogon::HttpRequest::newHttpRequest();
            for(const auto &[key, value]: parameters)
                req->setParameter(key, value);
            handler(req, [dbClient, promise](const drogon::HttpResponsePtr &resp) {
                *dbClient << "ROLLBACK";
                promise->set_value(resp);
            });
        });
        return future.get();
    }

    void expectIds(const Handler &handler,
                   const Parameters &parameters,
                   const std::set<int> &expected,
                   const int total,
                   const std::string &setup = "") {
        const auto resp = callList(handler, parameters, setup);
        ASSERT_EQ(resp->getStatusCode(), drogon::k200OK) << parameters.front().second;
        const auto &json = *resp->getJsonObject();
        std::set<int> ids;
        for(const auto &row: json["data"])
            ids.insert(row["id"].asInt());
        EXPECT_EQ(ids, expected) << parameters.front().second;
        EXPECT_EQ(json["total"].asInt(), total) << parameters.front().second;
    }

    void expectSelectsByIds(const Handler &handler) {
        expectIds(handler, {{"ids", "2"}}, {2}, 1);
        expectIds(handler, {{"ids", "1,2"}}, {1, 2}, 2);
        expectIds(handler, {{"ids", "2,99999"}}, {2}, 1);
        expectIds(handler, {{"ids", "99999"}}, {}, 0);
    }
}

TEST(IdsFilterTest, ShippingProfiles) {
    const api::v1::ShippingProfile controller;
    expectSelectsByIds(listOf(controller));
}

TEST(IdsFilterTest, Users) {
    const api::v1::User controller;
    expectSelectsByIds(listOf(controller));
}

TEST(IdsFilterTest, Addresses) {
    const api::v1::Address controller;
    expectSelectsByIds(listOf(controller));
}

TEST(IdsFilterTest, Orders) {
    const api::v1::Order controller;
    expectSelectsByIds([&controller](const auto &req, Callback &&callback) {
        controller.getListAdmin(req, std::move(callback));
    });
}

TEST(IdsFilterTest, InvalidValueIsRejected) {
    const api::v1::ShippingProfile profiles;
    const api::v1::Order orders;
    const Handler ordersList = [&orders](const auto &req, Callback &&callback) {
        orders.getListAdmin(req, std::move(callback));
    };
    for(const auto *const value: {"", "abc", "1,", ",1", "1,,2", "0", "-1", "1 ", "1.5", "99999999999", "1) OR (1=1"}) {
        EXPECT_EQ(callList(listOf(profiles), {{"ids", value}})->getStatusCode(), drogon::k400BadRequest) << value;
        EXPECT_EQ(callList(ordersList, {{"ids", value}})->getStatusCode(), drogon::k400BadRequest) << value;
    }
}

TEST(IdsFilterTest, DefaultLimitDoesNotCutOffRequestedRecords) {
    const api::v1::ShippingProfile controller;
    std::set<int> expected;
    std::string ids;
    for(int id = 1001; id <= 1030; ++id) {
        expected.insert(id);
        ids += (ids.empty() ? "" : ",") + std::to_string(id);
    }

    expectIds(listOf(controller),
              {{"ids", ids}},
              expected,
              30,
              "INSERT INTO shipping_profile (id, title, country_id, postal_code, processing_time) "
              "SELECT n, 'Profile' || n, 1, '00000', 1 FROM generate_series(1001, 1030) n");
}

TEST(IdsFilterTest, MoreIdsThanAPageHoldsAreRejected) {
    const api::v1::ShippingProfile controller;
    std::string ids = "1";
    for(int id = 2; id <= maxPageSize; ++id)
        ids += "," + std::to_string(id);

    expectIds(listOf(controller), {{"ids", ids}}, {1, 2}, 2);
    EXPECT_EQ(callList(listOf(controller), {{"ids", ids + ",101"}})->getStatusCode(), drogon::k400BadRequest);
}

TEST(IdsFilterTest, ExplicitLimitStillPages) {
    const api::v1::ShippingProfile controller;
    const auto resp = callList(listOf(controller), {{"ids", "1,2"}, {"limit", "1"}});

    ASSERT_EQ(resp->getStatusCode(), drogon::k200OK);
    EXPECT_EQ((*resp->getJsonObject())["data"].size(), 1U);
    EXPECT_EQ((*resp->getJsonObject())["total"].asInt(), 2);
}

TEST_F(OwnershipTest, IdsCannotReachOtherUsersRecords) {
    const auto other = call(drogon::Get, "/api/v1/address?ids=1");
    ASSERT_EQ(other->getStatusCode(), drogon::k200OK);
    EXPECT_TRUE((*other->getJsonObject())["data"].empty());

    expectOnlyOwnRows("/api/v1/address?ids=1,2", "user_id", 2);
}

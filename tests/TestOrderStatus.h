#pragma once

#include "TestItemSearch.h"

// Fulfillment statuses, tracking and refunds. Fixtures: order 1 of user 1 is delivered, order 2 of the caller
// (user 2, "shopper-token") is being crated.
class OrderStatusTest : public ItemSearchTest {
public:
    static constexpr auto shopper = "shopper-token";

    drogon::HttpResponsePtr setStatus(const int orderId, const Json::Value &body) {
        return call(drogon::Put, fmt::format("/api/v1/order/admin/{}/status", orderId), body, admin);
    }

    static Json::Value status(const std::string &value) {
        Json::Value body;
        body["status"] = value;
        return body;
    }

    static Json::Value inTransit() {
        auto body = status("Transit");
        body["tracking_carrier"] = "FedEx Priority";
        body["tracking_number"] = "7712-0001";
        return body;
    }

    void expectStatus(const int orderId, const Json::Value &body, const drogon::HttpStatusCode code) {
        const auto resp = setStatus(orderId, body);
        EXPECT_EQ(resp->getStatusCode(), code) << orderId << " " << body.toStyledString();
    }

    std::set<int> listed(const Parameters &parameters) {
        const auto json = get("/api/v1/order/admin", parameters, admin);
        const auto rows = ids(json["data"]);
        EXPECT_EQ(json["total"].asUInt(), rows.size()) << json.toStyledString();
        return {rows.begin(), rows.end()};
    }
};

TEST_F(OrderStatusTest, AnOrderIsConfirmedAndNumbered) {
    ASSERT_EQ(call(drogon::Post, "/api/v1/basketitem", basketItem(3))->getStatusCode(), drogon::k201Created);
    const auto created = call(drogon::Post, "/api/v1/order", order(3, 2));
    ASSERT_EQ(created->getStatusCode(), drogon::k201Created);

    const auto &json = *created->getJsonObject();
    EXPECT_EQ(json["status"].asString(), "Confirmed");
    EXPECT_EQ(json["number"].asString(), fmt::format("FFA-{:05}", json["id"].asInt()));
    EXPECT_EQ(json["tracking_number"].asString(), "");
    EXPECT_TRUE(json["refunded_at"].isNull());
}

TEST_F(OrderStatusTest, MovesThroughItsStagesInOrder) {
    expectStatus(2, status("Delivered"), drogon::k409Conflict);
    expectStatus(2, status("Confirmed"), drogon::k409Conflict);
    expectStatus(2, inTransit(), drogon::k200OK);
    expectStatus(2, status("Crating"), drogon::k409Conflict);
    expectStatus(2, status("Delivered"), drogon::k200OK);
    expectStatus(2, inTransit(), drogon::k409Conflict);
    expectStatus(2, status("Refunded"), drogon::k200OK);
    expectStatus(2, status("Delivered"), drogon::k409Conflict);
}

TEST_F(OrderStatusTest, ShippingNeedsCarrierAndTrackingNumber) {
    expectStatus(2, status("Transit"), drogon::k400BadRequest);
    auto body = status("Transit");
    body["tracking_number"] = "7712-0001";
    expectStatus(2, body, drogon::k400BadRequest);
    body = inTransit();
    body["tracking_number"] = "";
    expectStatus(2, body, drogon::k400BadRequest);
    EXPECT_EQ(read("/api/v1/order/2", shopper)["status"].asString(), "Crating");

    expectStatus(2, inTransit(), drogon::k200OK);
    // The number can be corrected, not erased.
    body = inTransit();
    body["tracking_number"] = "7712-0002";
    expectStatus(2, body, drogon::k200OK);
    body["tracking_number"] = "";
    expectStatus(2, body, drogon::k400BadRequest);
}

TEST_F(OrderStatusTest, TheOwnerSeesStatusTrackingAndNote) {
    auto body = inTransit();
    body["note"] = "Left the studio today";
    expectStatus(2, body, drogon::k200OK);

    const auto one = read("/api/v1/order/2", shopper);
    EXPECT_EQ(one["status"].asString(), "Transit");
    EXPECT_EQ(one["tracking_carrier"].asString(), "FedEx Priority");
    EXPECT_EQ(one["tracking_number"].asString(), "7712-0001");
    EXPECT_EQ(one["note"].asString(), "Left the studio today");
    EXPECT_EQ(one["number"].asString(), "FFA-00002");

    const auto list = read("/api/v1/order", shopper);
    ASSERT_EQ(list["data"].size(), 1U);
    EXPECT_EQ(list["data"][0]["tracking_number"].asString(), "7712-0001");
}

TEST_F(OrderStatusTest, ARefundIsRecorded) {
    auto body = status("Refunded");
    body["refund_reference"] = "gpay-refund-17";
    expectStatus(1, body, drogon::k200OK);

    const auto one = read("/api/v1/order/admin/1");
    EXPECT_EQ(one["refund_reference"].asString(), "gpay-refund-17");
    ASSERT_TRUE(one["refunded_at"].isString()) << one.toStyledString();
    EXPECT_FALSE(one["refunded_at"].asString().empty());
}

TEST_F(OrderStatusTest, BadStatusRequestsAreRejected) {
    Json::Value missing;
    missing["note"] = "no status";
    expectStatus(2, missing, drogon::k400BadRequest);
    expectStatus(2, status("Shipped"), drogon::k400BadRequest);
    auto wrong = status("Crating");
    wrong["tracking_number"] = 5;
    expectStatus(2, wrong, drogon::k400BadRequest);
    expectStatus(10000, status("Crating"), drogon::k404NotFound);
}

TEST_F(OrderStatusTest, AWholeRecordUpdateCannotSkipStages) {
    Json::Value body;
    body["basket_id"] = 2;
    body["total"] = "200";
    body["total_ex_taxes"] = "180";
    body["tax_rate"] = "0.1";
    body["taxes"] = "20";
    body["user_id"] = 2;
    body["address_id"] = 2;
    body["status"] = "Delivered";
    EXPECT_EQ(call(drogon::Put, "/api/v1/order/admin/2", body, admin)->getStatusCode(), drogon::k409Conflict);

    expectStatus(2, inTransit(), drogon::k200OK);
    body.removeMember("status");
    ASSERT_EQ(call(drogon::Put, "/api/v1/order/admin/2", body, admin)->getStatusCode(), drogon::k200OK);
    const auto one = read("/api/v1/order/2", shopper);
    EXPECT_EQ(one["status"].asString(), "Transit");
    EXPECT_EQ(one["tracking_number"].asString(), "7712-0001");
}

TEST_F(OrderStatusTest, AdminFiltersAndSearches) {
    EXPECT_EQ(listed({}), std::set<int>({1, 2}));
    EXPECT_EQ(listed({{"status", "to_fulfill"}}), std::set<int>({2}));
    EXPECT_EQ(listed({{"status", "Delivered"}}), std::set<int>({1}));
    EXPECT_TRUE(listed({{"status", "bogus' OR '1'='1"}}).empty());
    EXPECT_EQ(listed({{"q", "ffa-00002"}}), std::set<int>({2}));
    EXPECT_EQ(listed({{"q", "user1@example"}}), std::set<int>({1}));
    EXPECT_EQ(listed({{"q", "user two"}}), std::set<int>({2}));
    EXPECT_TRUE(listed({{"q", "nobody"}}).empty());

    ASSERT_EQ(read("/api/v1/order?q=ffa-00001", shopper)["total"].asInt(), 0) << "only the caller's own orders";
}

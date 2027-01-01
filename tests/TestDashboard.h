#pragma once

#include "TestUserAccount.h"

// The admin dashboard. Fixtures: order 1 (user 1, delivered, 100, one work: item 1) and order 2 (user 2, being
// crated, 200, two of item 2). Item 1 is in collection1 and collection2, item 2 in collection1.
class DashboardTest : public OrderStatusTest {
public:
    Json::Value dashboard() {
        return read("/api/v1/dashboard/admin", admin);
    }

    static std::vector<int> column(const Json::Value &rows, const std::string &name) {
        std::vector<int> values;
        for(const auto &row: rows)
            values.push_back(row[name].asInt());
        return values;
    }

    // An order of one work (item 1), placed by the caller.
    Json::Value placeOrder() {
        EXPECT_EQ(call(drogon::Post, "/api/v1/basketitem", basketItem(3))->getStatusCode(), drogon::k201Created);
        const auto created = call(drogon::Post, "/api/v1/order", order(3, 2));
        EXPECT_EQ(created->getStatusCode(), drogon::k201Created);
        return *created->getJsonObject();
    }
};

TEST_F(DashboardTest, TotalsCoverEveryOrder) {
    const auto json = dashboard();
    EXPECT_DOUBLE_EQ(json["revenue"].asDouble(), 300);
    EXPECT_EQ(json["orders"].asInt(), 2);
    EXPECT_EQ(json["pieces_sold"].asInt(), 3);
    // Two fixture items and the three works of the search tests, hidden ones included.
    EXPECT_EQ(json["items"].asInt(), 5);
    EXPECT_EQ(json["to_fulfill"].asInt(), 1);
    EXPECT_EQ(json["in_transit"].asInt(), 0);
    EXPECT_EQ(json["average_order"].asInt(), 150);
}

TEST_F(DashboardTest, ListsWhatWaitsToBeShippedOldestFirst) {
    const int placed = placeOrder()["id"].asInt();

    const auto queue = dashboard()["fulfillment_queue"];
    ASSERT_EQ(column(queue, "id"), std::vector<int>({2, placed})) << queue.toStyledString();
    EXPECT_EQ(queue[0]["number"].asString(), "FFA-00002");
    EXPECT_EQ(queue[0]["name"].asString(), "User Two");
    EXPECT_EQ(queue[0]["city"].asString(), "City2");
    EXPECT_EQ(queue[0]["country"].asString(), "Country2");
    EXPECT_DOUBLE_EQ(queue[0]["total"].asDouble(), 200);
    EXPECT_EQ(queue[0]["status"].asString(), "Crating");
    EXPECT_TRUE(queue[0]["src"].asString().ends_with("/media2.png")) << queue.toStyledString();

    expectStatus(2, inTransit(), drogon::k200OK);
    const auto after = dashboard();
    EXPECT_EQ(column(after["fulfillment_queue"], "id"), std::vector<int>({placed}));
    EXPECT_EQ(after["to_fulfill"].asInt(), 1);
    EXPECT_EQ(after["in_transit"].asInt(), 1);
}

TEST_F(DashboardTest, RefundedOrdersAreNotRevenue) {
    const int placed = placeOrder()["id"].asInt();
    expectStatus(placed, status("Refunded"), drogon::k200OK);

    const auto json = dashboard();
    EXPECT_DOUBLE_EQ(json["revenue"].asDouble(), 300);
    EXPECT_EQ(json["orders"].asInt(), 3);
    EXPECT_EQ(json["pieces_sold"].asInt(), 3);
    EXPECT_EQ(json["average_order"].asInt(), 150);
    // The refunded order stays among the recent ones, newest first.
    const auto &recent = json["recent_orders"];
    ASSERT_EQ(column(recent, "id"), std::vector<int>({placed, 2, 1})) << recent.toStyledString();
    EXPECT_EQ(recent[0]["status"].asString(), "Refunded");
    EXPECT_EQ(recent[0]["works"].asInt(), 1);
    EXPECT_EQ(recent[1]["works"].asInt(), 2);
    EXPECT_EQ(recent[2]["name"].asString(), "User One");
}

TEST_F(DashboardTest, RanksCollectionsByWorksSold) {
    const auto top = dashboard()["top_collections"];
    ASSERT_EQ(column(top, "id"), std::vector<int>({1, 2, coast})) << top.toStyledString();
    EXPECT_EQ(column(top, "sold"), std::vector<int>({3, 1, 0}));
    EXPECT_EQ(top[0]["title"].asString(), "Collection1");
}

TEST_F(DashboardTest, IsForAdminsOnly) {
    EXPECT_EQ(call(drogon::Get, "/api/v1/dashboard/admin")->getStatusCode(), drogon::k403Forbidden);
    EXPECT_EQ(call(drogon::Get, "/api/v1/dashboard/admin", Json::nullValue, "")->getStatusCode(),
              drogon::k401Unauthorized);
}

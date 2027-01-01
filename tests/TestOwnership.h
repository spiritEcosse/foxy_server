#pragma once

#include "TestAuthorization.h"

// The caller is user 2 ("shopper-token"). Address, basket, basket item and order 1 belong to user 1.
class OwnershipTest : public AuthorizationTest {
public:
    drogon::HttpResponsePtr call(const drogon::HttpMethod method,
                                 const std::string &path,
                                 const Json::Value &body = Json::nullValue,
                                 const std::string &token = "shopper-token") {
        const auto req =
            body.isNull() ? drogon::HttpRequest::newHttpRequest() : drogon::HttpRequest::newHttpJsonRequest(body);
        req->setMethod(method);
        req->setPath(path.substr(0, path.find('?')));
        if(const auto query = path.find('?'); query != std::string::npos) {
            const auto pair = path.substr(query + 1);
            req->setParameter(pair.substr(0, pair.find('=')), pair.substr(pair.find('=') + 1));
        }
        req->addHeader("Authorization", "Bearer " + token);
        const auto [result, resp] = client->sendRequest(req, 10);
        EXPECT_EQ(result, drogon::ReqResult::Ok) << path;
        return resp;
    }

    void expectNotFound(const drogon::HttpMethod method,
                        const std::string &path,
                        const Json::Value &body = Json::nullValue) {
        EXPECT_EQ(call(method, path, body)->getStatusCode(), drogon::k404NotFound)
            << method << " " << path << " " << body.toStyledString();
    }

    void expectOnlyOwnRows(const std::string &path, const std::string &key, const int expected) {
        const auto resp = call(drogon::Get, path);
        ASSERT_EQ(resp->getStatusCode(), drogon::k200OK) << path;
        const auto &data = (*resp->getJsonObject())["data"];
        ASSERT_FALSE(data.empty()) << path;
        for(const auto &row: data) {
            EXPECT_EQ(row[key].asInt(), expected) << path << " " << row.toStyledString();
        }
    }

    static Json::Value address(const int userId) {
        Json::Value body;
        body["address"] = "Street";
        body["city"] = "City";
        body["zipcode"] = "00000";
        body["country_id"] = 1;
        body["user_id"] = userId;
        return body;
    }

    static Json::Value basket(const int userId) {
        Json::Value body;
        body["user_id"] = userId;
        return body;
    }

    static Json::Value basketItem(const int basketId, const int id = 0) {
        Json::Value body;
        if(id)
            body["id"] = id;
        body["basket_id"] = basketId;
        body["item_id"] = 1;
        return body;
    }

    static Json::Value items(std::initializer_list<Json::Value> list) {
        Json::Value body;
        for(const auto &item: list)
            body["items"].append(item);
        return body;
    }

    static Json::Value order(const int basketId, const int addressId) {
        Json::Value body;
        body["basket_id"] = basketId;
        body["address_id"] = addressId;
        body["user_id"] = 1;
        body["total"] = "1";
        body["total_ex_taxes"] = "1";
        body["tax_rate"] = "1";
        body["taxes"] = "1";
        return body;
    }
};

TEST_F(OwnershipTest, OtherUsersRecordsCannotBeRead) {
    for(const auto *const path: {"/api/v1/basket/1", "/api/v1/basketitem/1", "/api/v1/order/1", "/api/v1/user/1"}) {
        expectNotFound(drogon::Get, path);
    }
}

TEST_F(OwnershipTest, OwnRecordsCanBeRead) {
    for(const auto *const path: {"/api/v1/basket/2", "/api/v1/basketitem/2", "/api/v1/order/2", "/api/v1/user/2"}) {
        EXPECT_EQ(call(drogon::Get, path)->getStatusCode(), drogon::k200OK) << path;
    }
}

TEST_F(OwnershipTest, MalformedIdIsNotFound) {
    for(const auto *const path: {"/api/v1/basket/2_0", "/api/v1/basket/2abc", "/api/v1/order/99999999999"}) {
        expectNotFound(drogon::Get, path);
    }
}

TEST_F(OwnershipTest, ListsContainOnlyOwnRecords) {
    expectOnlyOwnRows("/api/v1/address", "user_id", 2);
    expectOnlyOwnRows("/api/v1/address?user_id=1", "user_id", 2);
    expectOnlyOwnRows("/api/v1/basket", "user_id", 2);
    expectOnlyOwnRows("/api/v1/basket?user_id=1", "user_id", 2);
    expectOnlyOwnRows("/api/v1/order", "user_id", 2);
    expectOnlyOwnRows("/api/v1/order?user_id=1", "user_id", 2);
    expectOnlyOwnRows("/api/v1/basketitem", "basket_id", 2);
    expectOnlyOwnRows("/api/v1/basketitem?owner_id=1", "basket_id", 2);
}

TEST_F(OwnershipTest, OtherUsersRecordsCannotBeChanged) {
    expectNotFound(drogon::Put, "/api/v1/address/1", address(2));
    expectNotFound(drogon::Put, "/api/v1/basket/1", basket(2));
    expectNotFound(drogon::Put, "/api/v1/basketitem/items", items({basketItem(2, 1)}));
    expectNotFound(drogon::Put, "/api/v1/basketitem/items", items({basketItem(2, 2), basketItem(2, 1)}));
    expectNotFound(drogon::Delete, "/api/v1/basket/1");
    expectNotFound(drogon::Delete, "/api/v1/basketitem/1");
    expectNotFound(drogon::Delete, "/api/v1/user/1");
}

TEST_F(OwnershipTest, OtherUsersRecordsCannotBeReferenced) {
    expectNotFound(drogon::Post, "/api/v1/basketitem", basketItem(1));
    expectNotFound(drogon::Put, "/api/v1/basketitem/items", items({basketItem(1, 2)}));
    expectNotFound(drogon::Post, "/api/v1/order", order(1, 2));
    expectNotFound(drogon::Post, "/api/v1/order", order(3, 1));
}

TEST_F(OwnershipTest, InvalidBodyIsRejected) {
    Json::Value body = basketItem(2);
    body["basket_id"] = true;
    EXPECT_EQ(call(drogon::Post, "/api/v1/basketitem", body)->getStatusCode(), drogon::k400BadRequest);
    EXPECT_EQ(call(drogon::Post, "/api/v1/basketitem", Json::Value(Json::arrayValue))->getStatusCode(),
              drogon::k400BadRequest);
    EXPECT_EQ(call(drogon::Put, "/api/v1/basketitem/items", items({basketItem(2)}))->getStatusCode(),
              drogon::k400BadRequest);
}

TEST_F(OwnershipTest, TokenWithoutAccountIsForbidden) {
    EXPECT_EQ(call(drogon::Get, "/api/v1/address", Json::nullValue, "stranger-token")->getStatusCode(),
              drogon::k403Forbidden);
}

TEST_F(OwnershipTest, CallerBecomesOwnerOfWhatTheyWrite) {
    const auto createdAddress = call(drogon::Post, "/api/v1/address", address(1));
    ASSERT_EQ(createdAddress->getStatusCode(), drogon::k201Created);
    EXPECT_EQ((*createdAddress->getJsonObject())["user_id"].asInt(), 2);

    const auto updatedAddress = call(drogon::Put, "/api/v1/address/2", address(1));
    ASSERT_EQ(updatedAddress->getStatusCode(), drogon::k200OK);
    EXPECT_EQ((*updatedAddress->getJsonObject())["user_id"].asInt(), 2);

    const auto createdBasket = call(drogon::Post, "/api/v1/basket", basket(1));
    ASSERT_EQ(createdBasket->getStatusCode(), drogon::k201Created);
    EXPECT_EQ((*createdBasket->getJsonObject())["user_id"].asInt(), 2);
}

TEST_F(OwnershipTest, OwnBasketCanBeFilledAndOrdered) {
    const auto added = call(drogon::Post, "/api/v1/basketitem", basketItem(3));
    ASSERT_EQ(added->getStatusCode(), drogon::k201Created);
    const int id = (*added->getJsonObject())["id"].asInt();
    for(const int basketId: {4, 3}) {
        EXPECT_EQ(call(drogon::Put, "/api/v1/basketitem/items", items({basketItem(basketId, id)}))->getStatusCode(),
                  drogon::k200OK);
    }
    const auto created = call(drogon::Post, "/api/v1/order", order(3, 2));
    ASSERT_EQ(created->getStatusCode(), drogon::k201Created);
    EXPECT_EQ((*created->getJsonObject())["user_id"].asInt(), 2);
}

TEST_F(OwnershipTest, BasketItemPriceComesFromTheItem) {
    Json::Value body = basketItem(3);
    body["price"] = "0.01";
    const auto added = call(drogon::Post, "/api/v1/basketitem", body);
    ASSERT_EQ(added->getStatusCode(), drogon::k201Created);
    EXPECT_DOUBLE_EQ((*added->getJsonObject())["price"].asDouble(), 100.0);

    body["id"] = (*added->getJsonObject())["id"];
    body["item_id"] = 2;
    const auto updated = call(drogon::Put, "/api/v1/basketitem/items", items({body}));
    ASSERT_EQ(updated->getStatusCode(), drogon::k200OK);
    EXPECT_DOUBLE_EQ((*updated->getJsonObject())["items"][0]["price"].asDouble(), 200.0);
}

TEST_F(OwnershipTest, UnknownItemCannotBeAdded) {
    Json::Value body = basketItem(3);
    body["item_id"] = 10000;
    expectNotFound(drogon::Post, "/api/v1/basketitem", body);
}

// The latest financial details of the fixtures carry a tax rate of 0.10.
TEST_F(OwnershipTest, OrderAmountsAndStateAreSetByTheServer) {
    ASSERT_EQ(call(drogon::Post, "/api/v1/basketitem", basketItem(3))->getStatusCode(), drogon::k201Created);
    Json::Value body = order(3, 2);
    body["status"] = "Delivered";
    body["returned"] = true;
    const auto created = call(drogon::Post, "/api/v1/order", body);
    ASSERT_EQ(created->getStatusCode(), drogon::k201Created);
    const auto &json = *created->getJsonObject();
    EXPECT_EQ(json["status"].asString(), "Confirmed");
    EXPECT_FALSE(json["returned"].asBool());
    EXPECT_DOUBLE_EQ(json["total_ex_taxes"].asDouble(), 100.0);
    EXPECT_DOUBLE_EQ(json["tax_rate"].asDouble(), 0.1);
    EXPECT_DOUBLE_EQ(json["taxes"].asDouble(), 10.0);
    EXPECT_DOUBLE_EQ(json["total"].asDouble(), 110.0);
}

TEST_F(OwnershipTest, OrderNeedsOnlyBasketAndAddress) {
    ASSERT_EQ(call(drogon::Post, "/api/v1/basketitem", basketItem(3))->getStatusCode(), drogon::k201Created);
    Json::Value body;
    body["basket_id"] = 3;
    EXPECT_EQ(call(drogon::Post, "/api/v1/order", body)->getStatusCode(), drogon::k400BadRequest);
    body["address_id"] = 2;
    EXPECT_EQ(call(drogon::Post, "/api/v1/order", body)->getStatusCode(), drogon::k201Created);
}

TEST_F(OwnershipTest, EmptyBasketCannotBeOrdered) {
    expectNotFound(drogon::Post, "/api/v1/order", order(3, 2));
}

// Basket 2 and its item 2 belong to the caller and are already ordered.
TEST_F(OwnershipTest, OrderedBasketCannotBeChanged) {
    expectNotFound(drogon::Post, "/api/v1/basketitem", basketItem(2));
    expectNotFound(drogon::Put, "/api/v1/basketitem/items", items({basketItem(3, 2)}));
    expectNotFound(drogon::Delete, "/api/v1/basketitem/2");
    expectNotFound(drogon::Delete, "/api/v1/basket/2");
    EXPECT_EQ(call(drogon::Put, "/api/v1/basket/2", basket(2))->getStatusCode(), drogon::k200OK);
}

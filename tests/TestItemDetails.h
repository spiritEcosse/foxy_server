#pragma once

#include <chrono>
#include "TestOwnership.h"

// Artwork details, availability and what the public may see of an item, over HTTP.
class ItemDetailsTest : public OwnershipTest {
public:
    static constexpr auto admin = "admin-token";

    void TearDown() override {
        for(const int id: created) {
            call(drogon::Delete, fmt::format("/api/v1/item/admin/{}", id), Json::nullValue, admin);
        }
        OwnershipTest::TearDown();
    }

    static Json::Value minimalItem(const std::string &slug) {
        Json::Value body;
        body["title"] = "Still Water";
        body["slug"] = slug;
        body["price"] = 300;
        body["shipping_profile_id"] = 1;
        return body;
    }

    static Json::Value details() {
        Json::Value body;
        body["medium"] = "Oil on canvas";
        body["dimensions"] = "36 × 48 in";
        body["year"] = 2025;
        body["sku"] = "FFA-001";
        body["edition"] = "Original (1 of 1)";
        body["orientation"] = "landscape";
        body["availability"] = "reserved";
        body["artist_note"] = "Painted by the lake";
        body["scripture_quote"] = "Be still, and know that I am God";
        body["meta_title"] = "Still Water, an original oil";
        body["focus_keyword"] = "lake painting";
        return body;
    }

    // Creates an item that TearDown removes.
    Json::Value create(const Json::Value &body) {
        const auto resp = call(drogon::Post, "/api/v1/item/admin", body, admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created) << body.toStyledString();
        const auto json = resp->getJsonObject();
        if(!json)
            return {};
        created.push_back((*json)["id"].asInt());
        return *json;
    }

    Json::Value read(const std::string &path, const std::string &token = admin) {
        const auto resp = call(drogon::Get, path, Json::nullValue, token);
        EXPECT_EQ(resp->getStatusCode(), drogon::k200OK) << path;
        const auto json = resp->getJsonObject();
        return json ? *json : Json::Value();
    }

    static void expectValues(const Json::Value &actual, const Json::Value &expected) {
        for(const auto &key: expected.getMemberNames()) {
            EXPECT_EQ(actual[key], expected[key]) << key << " in " << actual.toStyledString();
        }
    }

    std::vector<int> created;
};

TEST_F(ItemDetailsTest, DetailsAreSavedAndReadByAdmin) {
    auto body = minimalItem("details-admin");
    const auto added = details();
    for(const auto &key: added.getMemberNames())
        body[key] = added[key];

    const auto item = create(body);
    expectValues(item, added);

    expectValues(read(fmt::format("/api/v1/item/admin/{}", item["id"].asInt())), added);
}

TEST_F(ItemDetailsTest, TitleSlugPriceAndShippingProfileAreEnough) {
    const auto item = create(minimalItem("details-minimal"));

    EXPECT_EQ(item["availability"].asString(), "available");
    EXPECT_EQ(item["orientation"].asString(), "portrait");
    EXPECT_TRUE(item["enabled"].asBool()) << "a new item is shown unless the request says otherwise";
    ASSERT_TRUE(item.isMember("year"));
    EXPECT_TRUE(item["year"].isNull());
    EXPECT_EQ(item["shipping_profile_id"].asInt(), 1);
    for(const auto *const key: {"medium", "dimensions", "sku", "description", "meta_description", "meta_title"}) {
        ASSERT_TRUE(item.isMember(key)) << key;
        EXPECT_EQ(item[key].asString(), "") << key;
    }
}

TEST_F(ItemDetailsTest, PublicSeesDetailsButNotFocusKeyword) {
    auto body = minimalItem("details-public");
    auto added = details();
    for(const auto &key: added.getMemberNames())
        body[key] = added[key];
    const auto item = create(body);
    const int id = item["id"].asInt();
    Json::Value image;
    image["item_id"] = id;
    image["src"] = "details.png";
    image["type"] = "image";
    image["content_type"] = "image/png";
    image["sort"] = 1;
    ASSERT_EQ(call(drogon::Post, "/api/v1/media/admin", image, admin)->getStatusCode(), drogon::k201Created);
    added.removeMember("focus_keyword");

    const auto detail = read("/api/v1/item/details-public", "");
    expectValues(detail, added);
    EXPECT_FALSE(detail.isMember("focus_keyword"));

    bool listed = false;
    const auto list = read("/api/v1/item", "");
    for(const auto &row: list["data"]) {
        EXPECT_FALSE(row.isMember("focus_keyword"));
        if(row["id"].asInt() == id) {
            listed = true;
            expectValues(row, added);
        }
    }
    EXPECT_TRUE(listed) << list.toStyledString();
}

TEST_F(ItemDetailsTest, OwnerFacingRoutesDoNotShowFocusKeyword) {
    for(const auto *const path: {"/api/v1/basketitem/2", "/api/v1/basketitem", "/api/v1/order/2", "/api/v1/order"}) {
        const auto json = read(path, "shopper-token");
        EXPECT_EQ(json.toStyledString().find("focus_keyword"), std::string::npos) << path;
    }
    const auto collection = read("/api/v1/collection/collection1", "");
    EXPECT_EQ(collection.toStyledString().find("focus_keyword"), std::string::npos);
}

TEST_F(ItemDetailsTest, UpdateKeepsOptionalFieldsItDoesNotMention) {
    auto body = minimalItem("details-kept");
    const auto added = details();
    for(const auto &key: added.getMemberNames())
        body[key] = added[key];
    body["description"] = "Kept description";
    body["meta_description"] = "Kept meta";
    body["enabled"] = false;
    const int id = create(body)["id"].asInt();

    auto update = minimalItem("details-kept");
    update["title"] = "Renamed";
    const auto resp = call(drogon::Put, fmt::format("/api/v1/item/admin/{}", id), update, admin);
    ASSERT_EQ(resp->getStatusCode(), drogon::k200OK);

    const auto item = read(fmt::format("/api/v1/item/admin/{}", id));
    EXPECT_EQ(item["title"].asString(), "Renamed");
    expectValues(item, added);
    EXPECT_EQ(item["description"].asString(), "Kept description");
    EXPECT_EQ(item["meta_description"].asString(), "Kept meta");
    EXPECT_FALSE(item["enabled"].asBool());
}

TEST_F(ItemDetailsTest, UpdateClearsFieldsItEmpties) {
    auto body = minimalItem("details-cleared");
    const auto added = details();
    for(const auto &key: added.getMemberNames())
        body[key] = added[key];
    const int id = create(body)["id"].asInt();

    auto update = minimalItem("details-cleared");
    update["medium"] = "";
    update["year"] = Json::nullValue;
    ASSERT_EQ(call(drogon::Put, fmt::format("/api/v1/item/admin/{}", id), update, admin)->getStatusCode(),
              drogon::k200OK);

    const auto item = read(fmt::format("/api/v1/item/admin/{}", id));
    EXPECT_EQ(item["medium"].asString(), "");
    EXPECT_TRUE(item["year"].isNull());
    EXPECT_EQ(item["sku"].asString(), "FFA-001");
}

// Delivery estimates are counted from the shipping profile, so no work is saved without one.
TEST_F(ItemDetailsTest, ShippingProfileIsRequired) {
    const int id = create(minimalItem("details-shipped"))["id"].asInt();

    auto missing = minimalItem("details-unshipped");
    missing.removeMember("shipping_profile_id");
    auto empty = minimalItem("details-unshipped");
    empty["shipping_profile_id"] = Json::nullValue;

    for(const auto &body: {missing, empty}) {
        for(const auto &[method, path]: {std::pair{drogon::Post, std::string("/api/v1/item/admin")},
                                         std::pair{drogon::Put, fmt::format("/api/v1/item/admin/{}", id)}}) {
            const auto resp = call(method, path, body, admin);
            ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest) << path << " " << body.toStyledString();
            EXPECT_TRUE((*resp->getJsonObject()).isMember("shipping_profile_id")) << path;
        }
    }
}

TEST_F(ItemDetailsTest, YearCannotBeInTheFuture) {
    const auto today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
    const int thisYear = static_cast<int>(std::chrono::year_month_day{today}.year());

    auto body = minimalItem("details-this-year");
    body["year"] = thisYear;
    const auto item = create(body);
    EXPECT_EQ(item["year"].asInt(), thisYear);

    body["year"] = thisYear + 1;
    const auto update = call(drogon::Put, fmt::format("/api/v1/item/admin/{}", item["id"].asInt()), body, admin);
    body["slug"] = "details-next-year";
    const auto added = call(drogon::Post, "/api/v1/item/admin", body, admin);
    for(const auto &resp: {update, added}) {
        ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest);
        EXPECT_EQ((*resp->getJsonObject())["year"].asString(),
                  fmt::format("year must be a whole number from 1 to {}", thisYear));
    }
}

TEST_F(ItemDetailsTest, UnknownChoicesAreRejected) {
    const std::vector<std::pair<const char *, Json::Value>> wrong = {{"availability", "gone"},
                                                                     {"availability", 1},
                                                                     {"orientation", "round"},
                                                                     {"year", "2025"},
                                                                     {"year", 0},
                                                                     {"year", 2025.5},
                                                                     {"year", 10000}};
    for(const auto &[field, value]: wrong) {
        auto body = minimalItem("details-rejected");
        body[field] = value;
        const auto resp = call(drogon::Post, "/api/v1/item/admin", body, admin);
        ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest) << field << " " << value.toStyledString();
        EXPECT_TRUE((*resp->getJsonObject()).isMember(field)) << field;
    }
}

TEST_F(ItemDetailsTest, DisabledItemIsHiddenFromThePublic) {
    auto body = minimalItem("details-hidden");
    body["enabled"] = false;
    const int id = create(body)["id"].asInt();

    EXPECT_EQ(call(drogon::Get, fmt::format("/api/v1/item/{}", id), Json::nullValue, "")->getStatusCode(),
              drogon::k404NotFound);
    EXPECT_EQ(call(drogon::Get, "/api/v1/item/details-hidden", Json::nullValue, "")->getStatusCode(),
              drogon::k404NotFound);
    EXPECT_EQ(read(fmt::format("/api/v1/item/admin/{}", id))["title"].asString(), "Still Water");
}

// The alt text belongs to the picture, so a work shows the one of its main picture and keeps none of its own.
TEST_F(ItemDetailsTest, ListShowsTheAltTextOfTheMainPicture) {
    auto body = minimalItem("details-alt");
    body["image_alt"] = "Ignored";
    const auto item = create(body);
    EXPECT_FALSE(item.isMember("image_alt"));
    const int id = item["id"].asInt();

    for(const auto &[sort, alt]: {std::pair{2, "From the side"}, std::pair{1, "A lake at dawn"}}) {
        Json::Value image;
        image["item_id"] = id;
        image["src"] = fmt::format("alt{}.png", sort);
        image["type"] = "image";
        image["content_type"] = "image/png";
        image["sort"] = sort;
        image["alt"] = alt;
        ASSERT_EQ(call(drogon::Post, "/api/v1/media/admin", image, admin)->getStatusCode(), drogon::k201Created);
    }

    bool listed = false;
    const auto list = read("/api/v1/item", "");
    for(const auto &row: list["data"]) {
        if(row["id"].asInt() == id) {
            listed = true;
            EXPECT_EQ(row["alt"].asString(), "A lake at dawn");
        }
    }
    EXPECT_TRUE(listed) << list.toStyledString();
}

TEST_F(ItemDetailsTest, MediaKeepsItsAltText) {
    const int id = create(minimalItem("details-media"))["id"].asInt();
    Json::Value video;
    video["item_id"] = id;
    video["src"] = "walkaround.mp4";
    video["type"] = "video";
    video["content_type"] = "video/mp4";
    video["sort"] = 1;
    video["alt"] = "Walking past the painting";
    const auto added = call(drogon::Post, "/api/v1/media/admin", video, admin);
    ASSERT_EQ(added->getStatusCode(), drogon::k201Created);
    const int mediaId = (*added->getJsonObject())["id"].asInt();

    video.removeMember("alt");
    video["sort"] = 2;
    ASSERT_EQ(call(drogon::Put, fmt::format("/api/v1/media/admin/{}", mediaId), video, admin)->getStatusCode(),
              drogon::k200OK);

    const auto item = read(fmt::format("/api/v1/item/admin/{}", id));
    ASSERT_EQ(item["media"].size(), 1U);
    EXPECT_EQ(item["media"][0]["alt"].asString(), "Walking past the painting");
    EXPECT_EQ(item["media"][0]["sort"].asInt(), 2);
}

// Basket 3 belongs to the caller and is empty. Only an available work can be bought.
TEST_F(ItemDetailsTest, OnlyAnAvailableItemCanBeOrdered) {
    for(const auto *const availability: {"reserved", "sold", "prints_only"}) {
        auto body = minimalItem(fmt::format("details-order-{}", availability));
        body["availability"] = availability;
        const int id = create(body)["id"].asInt();
        auto line = basketItem(3);
        line["item_id"] = id;
        const auto added = call(drogon::Post, "/api/v1/basketitem", line);
        ASSERT_EQ(added->getStatusCode(), drogon::k201Created);

        const auto refused = call(drogon::Post, "/api/v1/order", order(3, 2));
        ASSERT_EQ(refused->getStatusCode(), drogon::k409Conflict) << availability;
        const auto &json = *refused->getJsonObject();
        ASSERT_EQ(json["item_ids"].size(), 1U) << json.toStyledString();
        EXPECT_EQ(json["item_ids"][0].asInt(), id);

        ASSERT_EQ(call(drogon::Delete, fmt::format("/api/v1/basketitem/{}", (*added->getJsonObject())["id"].asInt()))
                      ->getStatusCode(),
                  drogon::k204NoContent);
    }
}

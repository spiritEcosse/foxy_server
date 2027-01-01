#pragma once

#include "BaseTestClass.h"
#include "controllers/Item.h"

#include <gtest/gtest.h>

class ItemControllerTest : public BaseTestClass<ItemControllerTest, api::v1::Item> {
    static void setDetails(Json::Value &item,
                           const std::string &prefix,
                           const int year,
                           const std::string &orientation,
                           const std::string &availability) {
        for(const auto *const key:
            {"medium", "dimensions", "sku", "edition", "artist_note", "scripture_quote", "meta_title"}) {
            item[key] = fmt::format("{} {}", prefix, key);
        }
        item["year"] = year;
        item["orientation"] = orientation;
        item["availability"] = availability;
    }

    // What fixtures.sql holds for item 1.
    static void setFixtureDetails(Json::Value &item) {
        item["medium"] = "Oil on canvas";
        item["dimensions"] = "36 × 48 in";
        item["year"] = 2024;
        item["sku"] = "SKU-1";
        item["edition"] = "Original (1 of 1)";
        item["orientation"] = "landscape";
        item["availability"] = "available";
        item["artist_note"] = "Artist note 1";
        item["scripture_quote"] = "The Lord's verse 1";
        item["meta_title"] = "Meta title 1";
    }

    void setupExpectedValues() override {
        optionalKeys = {"description",
                        "meta_description",
                        "shipping_profile_id",
                        "medium",
                        "dimensions",
                        "year",
                        "sku",
                        "edition",
                        "orientation",
                        "availability",
                        "artist_note",
                        "scripture_quote",
                        "meta_title",
                        "focus_keyword"};
        setDetails(expectedValues, "mock", 2025, "square", "sold");
        expectedValues["focus_keyword"] = "mock focus_keyword";
        expectedValues["description"] = "mock description";
        expectedValues["meta_description"] = "mock meta description";
        expectedValues["price"] = 100.0;
        expectedValues["shipping_profile_id"] = 1;
        expectedValues["slug"] = "mock-slug";
        expectedValues["title"] = "mock title";
        expectedValues["enabled"] = true;
    }

    void setupUpdatedValues() override {
        setDetails(updatedValues, "new mock", 2026, "landscape", "prints_only");
        updatedValues["focus_keyword"] = "new mock focus_keyword";
        updatedValues["description"] = "new mock description";
        updatedValues["meta_description"] = "new mock meta description";
        updatedValues["price"] = 200.0;
        updatedValues["shipping_profile_id"] = 2;
        updatedValues["slug"] = "new-mock-slug";
        updatedValues["title"] = "new mock title";
        updatedValues["enabled"] = false;
    }

    void setupGetOneValues() override {
        setFixtureDetails(getOneValues);
        getOneValues["description"] = "Description1";
        getOneValues["meta_description"] = "Meta1";
        getOneValues["slug"] = "item1";
        getOneValues["title"] = "Item1";
        getOneValues["enabled"] = true;
        getOneValues["id"] = 1;
        getOneValues["shipping_profile_id"] = 1;
        getOneValues["price"] = 100.0;

        // Set up the "media" array
        Json::Value media = Json::arrayValue;
        Json::Value mediaEntry1;
        mediaEntry1["content_type"] = "image/png";
        mediaEntry1["id"] = 1;
        mediaEntry1["item_id"] = 1;
        mediaEntry1["sort"] = 1;
        mediaEntry1["src"] = "media1.png";
        mediaEntry1["alt"] = "Alt 1";
        mediaEntry1["type"] = "image";

        Json::Value mediaEntry2;
        mediaEntry2["content_type"] = "video/mp4";
        mediaEntry2["id"] = 3;
        mediaEntry2["item_id"] = 1;
        mediaEntry2["sort"] = 3;
        mediaEntry2["src"] = "media3.mp4";
        mediaEntry2["alt"] = "";
        mediaEntry2["type"] = "video";

        media.append(mediaEntry1);
        media.append(mediaEntry2);
        getOneValues["media"] = media;
    }

    void setupGetListValues() override {
        Json::Value data = Json::arrayValue;

        Json::Value item;
        setFixtureDetails(item);
        item["description"] = "Description1";
        item["enabled"] = true;
        item["id"] = 1;
        item["meta_description"] = "Meta1";
        item["price"] = 100.0;
        item["shipping_profile_id"] = 1;
        item["slug"] = "item1";
        item["src"] = "media1.png";
        item["alt"] = "Alt 1";
        item["src_video"] = "media3.mp4";
        item["title"] = "Item1";

        data.append(item);

        getListValues["_page"] = 1;
        getListValues["total"] = 1;
        getListValues["data"] = data;
    }

    void setupGetOneAdmin() override {
        setFixtureDetails(getOneAdminValues);
        getOneAdminValues["focus_keyword"] = "Focus 1";
        getOneAdminValues["description"] = "Description1";
        getOneAdminValues["enabled"] = true;
        getOneAdminValues["id"] = 1;
        getOneAdminValues["meta_description"] = "Meta1";
        getOneAdminValues["price"] = 100.0;
        getOneAdminValues["shipping_profile_id"] = 1;
        getOneAdminValues["slug"] = "item1";
        getOneAdminValues["title"] = "Item1";

        Json::Value mediaEntry1;
        mediaEntry1["id"] = 1;
        mediaEntry1["type"] = "image";
        mediaEntry1["src"] = "media1.png";
        mediaEntry1["alt"] = "Alt 1";
        mediaEntry1["content_type"] = "image/png";
        mediaEntry1["sort"] = 1;

        Json::Value mediaEntry2;
        mediaEntry2["content_type"] = "video/mp4";
        mediaEntry2["id"] = 3;
        mediaEntry2["sort"] = 3;
        mediaEntry2["src"] = "media3.mp4";
        mediaEntry2["alt"] = "";
        mediaEntry2["type"] = "video";

        Json::Value media = Json::arrayValue;
        media.append(mediaEntry1);
        media.append(mediaEntry2);
        getOneAdminValues["media"] = media;
    }

public:
    // checkJsonValue ignores keys it does not expect, so a removed key needs its own check.
    void testGetOneAdminHasNoTags() {
        auto promise = std::make_shared<std::promise<Json::Value>>();
        auto response = promise->get_future();
        drogon::app().getLoop()->queueInLoop([this, promise]() {
            controller.getOneAdmin(
                *reqPtr,
                [promise](const drogon::HttpResponsePtr &resp) {
                    const auto json = resp->getJsonObject();
                    promise->set_value(json ? *json : Json::Value());
                },
                "1");
        });
        const Json::Value item = response.get();
        ASSERT_TRUE(item.isMember("media"));
        EXPECT_FALSE(item.isMember("tags"));
    }
};

TEST_F(ItemControllerTest, Create200) {
    testCreate200();
}

TEST_F(ItemControllerTest, EmptyBody400) {
    testEmptyBody400();
}

TEST_F(ItemControllerTest, RequiredFields400) {
    testRequiredFields400();
}

TEST_F(ItemControllerTest, Delete204) {
    testDelete204();
}

TEST_F(ItemControllerTest, Update200) {
    testUpdate200();
}

TEST_F(ItemControllerTest, GetOne200) {
    testGetOne200();
}

TEST_F(ItemControllerTest, GetList200) {
    testGetList200();
}

TEST_F(ItemControllerTest, GetOne404) {
    testGetOne404();
}

TEST_F(ItemControllerTest, GetOneAdmin200) {
    testGetOneAdmin200();
}

TEST_F(ItemControllerTest, GetOneAdminHasNoTags) {
    testGetOneAdminHasNoTags();
}

TEST_F(ItemControllerTest, testDeleteItems) {
    testDeleteItems();
}

TEST_F(ItemControllerTest, testCreateItems) {
    testCreateItems();
}

TEST_F(ItemControllerTest, testUpdateItems) {
    testUpdateItems();
}

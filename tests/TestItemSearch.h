#pragma once

#include "TestItemDetails.h"

// Search, collection filter, sorting and related works. Fixtures give item 1 (2024, 100) in the enabled
// collection1; item 2 is disabled and must never show up in public.
class ItemSearchTest : public ItemDetailsTest {
public:
    using Parameters = std::vector<std::pair<std::string, std::string>>;

    void SetUp() override {
        ItemDetailsTest::SetUp();
        coast = createCollection("Coastal Light", "coastal-light");
        harbor = addWork("morning-harbor", "Morning Harbor", "Watercolor", "12 × 16 in", 2020, 150);
        evening = addWork("evening-field", "Evening Field", "Oil on linen", "20 × 24 in", 2026, 900);
        hills = addWork("quiet-hills", "Quiet Hills", "Acrylic", "30 × 40 in", 2023, 500);
        addToCollection(coast, harbor);
        addToCollection(coast, evening);
    }

    void TearDown() override {
        for(const int id: collections) {
            call(drogon::Delete, fmt::format("/api/v1/collection/admin/{}", id), Json::nullValue, admin);
        }
        ItemDetailsTest::TearDown();
    }

    int createCollection(const std::string &title, const std::string &slug) {
        Json::Value body;
        body["title"] = title;
        body["slug"] = slug;
        body["description"] = title;
        body["enabled"] = true;
        const auto resp = call(drogon::Post, "/api/v1/collection/admin", body, admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created);
        collections.push_back((*resp->getJsonObject())["id"].asInt());
        return collections.back();
    }

    void addToCollection(const int collectionId, const int itemId) {
        Json::Value line;
        line["collection_id"] = collectionId;
        line["item_id"] = itemId;
        const auto resp = call(drogon::Post, "/api/v1/collectionitem/admin/items", items({line}), admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created);
    }

    void addImage(const int itemId) {
        Json::Value image;
        image["item_id"] = itemId;
        image["src"] = fmt::format("work{}.png", itemId);
        image["type"] = "image";
        image["content_type"] = "image/png";
        image["sort"] = 1;
        image["alt"] = fmt::format("Alt of {}", itemId);
        EXPECT_EQ(call(drogon::Post, "/api/v1/media/admin", image, admin)->getStatusCode(), drogon::k201Created);
    }

    int addWork(const std::string &slug,
                const std::string &title,
                const std::string &medium,
                const std::string &dimensions,
                const int year,
                const int price,
                const Json::Value &extra = Json::objectValue) {
        auto body = minimalItem(slug);
        body["title"] = title;
        body["medium"] = medium;
        body["dimensions"] = dimensions;
        body["year"] = year;
        body["price"] = price;
        for(const auto &key: extra.getMemberNames())
            body[key] = extra[key];
        const int id = create(body)["id"].asInt();
        addImage(id);
        return id;
    }

    Json::Value get(const std::string &path, const Parameters &parameters, const std::string &token = "") {
        const auto req = drogon::HttpRequest::newHttpRequest();
        req->setPath(path);
        for(const auto &[key, value]: parameters)
            req->setParameter(key, value);
        if(!token.empty())
            req->addHeader("Authorization", "Bearer " + token);
        const auto [result, resp] = client->sendRequest(req, 10);
        EXPECT_EQ(result, drogon::ReqResult::Ok) << path;
        EXPECT_EQ(resp->getStatusCode(), drogon::k200OK) << path;
        const auto json = resp->getJsonObject();
        return json ? *json : Json::Value();
    }

    static std::vector<int> ids(const Json::Value &rows) {
        std::vector<int> result;
        for(const auto &row: rows)
            result.push_back(row["id"].asInt());
        return result;
    }

    std::set<int> found(const Parameters &parameters) {
        const auto json = get("/api/v1/item", parameters);
        const auto rows = ids(json["data"]);
        EXPECT_EQ(json["total"].asUInt(), rows.size()) << json.toStyledString();
        return {rows.begin(), rows.end()};
    }

    std::vector<int> sorted(const std::string &sort) {
        return ids(get("/api/v1/item", {{"sort", sort}})["data"]);
    }

    int coast{};
    int harbor{};
    int evening{};
    int hills{};
    std::vector<int> collections;
};

TEST_F(ItemSearchTest, SearchLooksForEveryWordInAnyField) {
    EXPECT_EQ(found({{"q", "harbor"}}), std::set<int>({harbor}));
    EXPECT_EQ(found({{"q", "HARBOR watercolor"}}), std::set<int>({harbor}));
    EXPECT_EQ(found({{"q", "linen"}}), std::set<int>({evening}));
    EXPECT_EQ(found({{"q", "30 × 40"}}), std::set<int>({hills}));
    EXPECT_EQ(found({{"q", "2026"}}), std::set<int>({evening}));
    EXPECT_EQ(found({{"q", "coastal"}}), std::set<int>({harbor, evening}));
    EXPECT_EQ(found({{"q", "coastal linen"}}), std::set<int>({evening}));
    EXPECT_TRUE(found({{"q", "harbor linen"}}).empty());
}

TEST_F(ItemSearchTest, SearchReadsVerseAndArtistNote) {
    Json::Value extra;
    extra["scripture_quote"] = "Deep calls to deep";
    extra["artist_note"] = "Painted near the pier";
    const int pier = addWork("pier", "Untitled", "Ink", "8 × 8 in", 2022, 80, extra);

    EXPECT_EQ(found({{"q", "deep calls"}}), std::set<int>({pier}));
    EXPECT_EQ(found({{"q", "near pier"}}), std::set<int>({pier}));
}

TEST_F(ItemSearchTest, SearchTreatsItsInputAsText) {
    for(const auto *const value: {"%", "_", "\\", "x' OR '1'='1", "');--"}) {
        EXPECT_TRUE(found({{"q", value}}).empty()) << value;
    }
    EXPECT_EQ(found({{"q", "   "}}).size(), 4U);
}

TEST_F(ItemSearchTest, FiltersByCollectionSlugOrId) {
    EXPECT_EQ(found({{"collection", "coastal-light"}}), std::set<int>({harbor, evening}));
    EXPECT_EQ(found({{"collection", std::to_string(coast)}}), std::set<int>({harbor, evening}));
    EXPECT_EQ(found({{"collection", "coastal-light"}, {"q", "harbor"}}), std::set<int>({harbor}));
    EXPECT_TRUE(found({{"collection", "collection2"}}).empty()) << "a disabled collection is not a filter";
    EXPECT_TRUE(found({{"collection", "no-such' OR '1'='1"}}).empty());
}

TEST_F(ItemSearchTest, SelectsByIds) {
    EXPECT_EQ(found({{"ids", fmt::format("{},{},2", harbor, hills)}}), std::set<int>({harbor, hills}));
}

TEST_F(ItemSearchTest, SortsByYearAndPrice) {
    EXPECT_EQ(sorted("new"), std::vector<int>({evening, 1, hills, harbor}));
    EXPECT_EQ(sorted("price_asc"), std::vector<int>({1, harbor, hills, evening}));
    EXPECT_EQ(sorted("price_desc"), std::vector<int>({evening, hills, harbor, 1}));
    EXPECT_EQ(sorted("featured"), std::vector<int>({hills, evening, harbor, 1}));
    EXPECT_EQ(sorted("price'; DROP TABLE item"), sorted("featured"));
}

TEST_F(ItemSearchTest, WorksWithoutYearComeLastInNewest) {
    const int undated = addWork("undated", "Undated", "Ink", "8 × 8 in", 2000, 70);
    auto update = minimalItem("undated");
    update["year"] = Json::nullValue;
    ASSERT_EQ(call(drogon::Put, fmt::format("/api/v1/item/admin/{}", undated), update, admin)->getStatusCode(),
              drogon::k200OK);

    EXPECT_EQ(sorted("new").back(), undated);
}

TEST_F(ItemSearchTest, PagesAndTotalCountOnlyWhatIsListed) {
    create(minimalItem("no-image"));

    const auto first = get("/api/v1/item", {{"limit", "3"}, {"sort", "price_asc"}});
    const auto second = get("/api/v1/item", {{"limit", "3"}, {"sort", "price_asc"}, {"page", "2"}});

    EXPECT_EQ(first["total"].asInt(), 4);
    EXPECT_EQ(ids(first["data"]), std::vector<int>({1, harbor, hills}));
    EXPECT_EQ(second["_page"].asInt(), 2);
    EXPECT_EQ(ids(second["data"]), std::vector<int>({evening}));
}

TEST_F(ItemSearchTest, RelatedWorksShareACollection) {
    Json::Value sold;
    sold["availability"] = "sold";
    const int first = addWork("shore-1", "Shore 1", "Oil", "8 × 8 in", 2021, 10, sold);
    Json::Value hidden;
    hidden["enabled"] = false;
    const int second = addWork("shore-2", "Shore 2", "Oil", "8 × 8 in", 2021, 10, hidden);
    addToCollection(coast, first);
    addToCollection(coast, second);

    const auto related = get("/api/v1/item/morning-harbor/related", {});

    EXPECT_EQ(ids(related["data"]), std::vector<int>({first, evening}));
    EXPECT_EQ(related["data"][0]["availability"].asString(), "sold");
    EXPECT_TRUE(related["data"][0].isMember("src"));
    EXPECT_EQ(related["data"][0]["alt"].asString(), fmt::format("Alt of {}", first));
    EXPECT_FALSE(related["data"][0].isMember("focus_keyword"));
    EXPECT_EQ(ids(get(fmt::format("/api/v1/item/{}/related", harbor), {})["data"]), ids(related["data"]));
    EXPECT_TRUE(get("/api/v1/item/quiet-hills/related", {})["data"].empty());
}

TEST_F(ItemSearchTest, RelatedWorksAreAtMostFour) {
    for(int number = 1; number <= 5; ++number) {
        const auto slug = fmt::format("shore-{}", number);
        addToCollection(coast, addWork(slug, slug, "Oil", "8 × 8 in", 2021, 10));
    }

    EXPECT_EQ(get("/api/v1/item/morning-harbor/related", {})["data"].size(), 4U);
}

TEST_F(ItemSearchTest, RelatedOfAHiddenOrUnknownWorkIsNotFound) {
    for(const auto *const path: {"/api/v1/item/item2/related",
                                 "/api/v1/item/2/related",
                                 "/api/v1/item/no-such/related",
                                 "/api/v1/item/10000/related"}) {
        EXPECT_EQ(call(drogon::Get, path, Json::nullValue, "")->getStatusCode(), drogon::k404NotFound) << path;
    }
}

TEST_F(ItemSearchTest, DetailNamesItsCollections) {
    const auto shown = get("/api/v1/item/item1", {});
    ASSERT_EQ(shown["collections"].size(), 1U) << "collection2 is disabled";
    EXPECT_EQ(shown["collections"][0]["id"].asInt(), 1);
    EXPECT_EQ(shown["collections"][0]["slug"].asString(), "collection1");
    EXPECT_EQ(shown["collections"][0]["title"].asString(), "Collection1");

    EXPECT_EQ(ids(get("/api/v1/item/admin/1", {}, admin)["collections"]), std::vector<int>({1, 2}));
}

TEST_F(ItemSearchTest, AdminSearchesAllItemsByTitleMediumAndSku) {
    Json::Value extra;
    extra["sku"] = "FFA-777";
    extra["enabled"] = false;
    const int hidden = addWork("hidden", "Hidden", "Gouache", "8 × 8 in", 2021, 10, extra);

    const auto listed = [this](const Parameters &parameters) {
        const auto json = get("/api/v1/item/admin", parameters, admin);
        const auto rows = ids(json["data"]);
        EXPECT_EQ(json["total"].asUInt(), rows.size()) << json.toStyledString();
        return std::set<int>(rows.begin(), rows.end());
    };

    EXPECT_EQ(listed({}), std::set<int>({1, 2, harbor, evening, hills, hidden}));
    EXPECT_EQ(listed({{"q", "ffa-777"}}), std::set<int>({hidden}));
    EXPECT_EQ(listed({{"q", "gouache"}}), std::set<int>({hidden}));
    EXPECT_EQ(listed({{"q", "harbor"}}), std::set<int>({harbor}));
    EXPECT_EQ(listed({{"collection", "collection2"}}), std::set<int>({1}));

    const auto found = get("/api/v1/item/admin", {{"q", "ffa-777"}}, admin);
    EXPECT_EQ(found["data"][0]["alt"].asString(), fmt::format("Alt of {}", hidden));
}

TEST_F(ItemSearchTest, CollectionsAreSearchedByTitleAndTagline) {
    const auto searched = [this](const std::string &query) {
        return ids(get("/api/v1/collection", {{"q", query}})["data"]);
    };

    EXPECT_EQ(searched("coastal light"), std::vector<int>({coast}));
    EXPECT_EQ(searched("TAGLINE 1"), std::vector<int>({1}));
    EXPECT_TRUE(searched("collection2").empty()) << "a disabled collection stays hidden";
    EXPECT_TRUE(searched("%").empty());
}

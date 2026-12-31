#pragma once

#include "TestDashboard.h"

// The studio's journal: every post is about one work, whose image is its cover.
class JournalTest : public ItemSearchTest {
public:
    Json::Value post(const std::string &slug, const int itemId) {
        Json::Value body;
        body["title"] = "Painting " + slug;
        body["slug"] = slug;
        body["tag"] = "Process";
        body["excerpt"] = "How it began";
        body["body"].append("First paragraph.");
        body["body"].append("Second paragraph.");
        body["item_id"] = itemId;
        return body;
    }

    Json::Value dated(const std::string &slug, const std::string &date) {
        auto body = post(slug, harbor);
        body["published_on"] = date;
        return body;
    }

    Json::Value publish(const Json::Value &body) {
        const auto resp = call(drogon::Post, "/api/v1/journal/admin", body, admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created) << body.toStyledString();
        const auto json = resp->getJsonObject();
        return json ? *json : Json::Value();
    }

    static std::vector<std::string> slugs(const Json::Value &rows) {
        std::vector<std::string> values;
        for(const auto &row: rows)
            values.push_back(row["slug"].asString());
        return values;
    }

    std::string cover() const {
        return fmt::format("/work{}.png", harbor);
    }
};

TEST_F(JournalTest, AnAdminWritesAPost) {
    const auto created = publish(post("first-light", harbor));

    EXPECT_EQ(created["item_id"].asInt(), harbor);
    EXPECT_EQ(created["body"].size(), 2);
    EXPECT_EQ(created["read_minutes"].asInt(), 1);
    // Today, unless the post names another day.
    EXPECT_EQ(created["published_on"].asString().size(), 10);
}

TEST_F(JournalTest, ReadingTimeFollowsTheText) {
    auto body = post("long-read", harbor);
    std::string words;
    for(int i = 0; i < 225; ++i)
        words += "word ";
    body["body"] = Json::arrayValue;
    body["body"].append(words);
    body["body"].append(words);

    EXPECT_EQ(publish(body)["read_minutes"].asInt(), 3);
}

TEST_F(JournalTest, APostNeedsItsTextAndItsWork) {
    for(const auto *const field: {"title", "slug", "tag", "excerpt", "body", "item_id"}) {
        auto body = post("incomplete", harbor);
        body.removeMember(field);
        EXPECT_EQ(call(drogon::Post, "/api/v1/journal/admin", body, admin)->getStatusCode(), drogon::k400BadRequest)
            << field;
    }
    Json::Value text("one string");
    Json::Value numbers(Json::arrayValue);
    numbers.append(1);
    for(const auto &wrong: {text, numbers, Json::Value(Json::arrayValue)}) {
        auto body = post("incomplete", harbor);
        body["body"] = wrong;
        EXPECT_EQ(call(drogon::Post, "/api/v1/journal/admin", body, admin)->getStatusCode(), drogon::k400BadRequest)
            << wrong.toStyledString();
    }
    for(const auto *const date: {"2026-02-30", "yesterday", "2026-1-5"}) {
        EXPECT_EQ(call(drogon::Post, "/api/v1/journal/admin", dated("incomplete", date), admin)->getStatusCode(),
                  drogon::k400BadRequest)
            << date;
    }
    EXPECT_EQ(call(drogon::Post, "/api/v1/journal/admin", post("incomplete", 999999), admin)->getStatusCode(),
              drogon::k400BadRequest);
}

TEST_F(JournalTest, ListsTheNewestFirstWithTheirCovers) {
    publish(dated("march", "2026-03-01"));
    publish(dated("june", "2026-06-01"));
    publish(dated("january", "2026-01-01"));

    const auto json = get("/api/v1/journal", {});
    EXPECT_EQ(json["total"].asInt(), 3);
    const auto &rows = json["data"];
    ASSERT_EQ(slugs(rows), std::vector<std::string>({"june", "march", "january"})) << json.toStyledString();
    EXPECT_EQ(rows[0]["excerpt"].asString(), "How it began");
    EXPECT_EQ(rows[0]["published_on"].asString(), "2026-06-01");
    EXPECT_TRUE(rows[0]["src"].asString().ends_with(cover())) << json.toStyledString();
    EXPECT_FALSE(rows[0].isMember("body"));
}

TEST_F(JournalTest, APostComesWithItsWorkAndThreeOthers) {
    for(const auto *const month: {"01", "02", "03", "04", "05"}) {
        publish(dated(fmt::format("month-{}", month), fmt::format("2026-{}-01", month)));
    }

    const auto json = get("/api/v1/journal/month-04", {});
    EXPECT_EQ(json["body"][1].asString(), "Second paragraph.");
    EXPECT_TRUE(json["src"].asString().ends_with(cover()));
    EXPECT_EQ(json["item"]["title"].asString(), "Morning Harbor");
    EXPECT_EQ(json["item"]["medium"].asString(), "Watercolor");
    EXPECT_DOUBLE_EQ(json["item"]["price"].asDouble(), 150);
    EXPECT_EQ(json["item"]["availability"].asString(), "available");
    EXPECT_EQ(slugs(json["more"]), std::vector<std::string>({"month-05", "month-03", "month-02"}));
    EXPECT_FALSE(json["more"][0].isMember("excerpt"));

    EXPECT_EQ(call(drogon::Get, "/api/v1/journal/no-such-post")->getStatusCode(), drogon::k404NotFound);
}

TEST_F(JournalTest, AnUpdateKeepsTheDateItDoesNotName) {
    const int id = publish(dated("spring", "2026-04-01"))["id"].asInt();
    const auto path = fmt::format("/api/v1/journal/admin/{}", id);
    auto body = post("spring", harbor);
    body["title"] = "Spring, again";

    EXPECT_EQ(call(drogon::Put, path, body, admin)->getStatusCode(), drogon::k200OK);
    const auto json = read(path);
    EXPECT_EQ(json["title"].asString(), "Spring, again");
    EXPECT_EQ(json["published_on"].asString(), "2026-04-01");
}

TEST_F(JournalTest, AHiddenOrDeletedWorkIsNotShown) {
    // Item 2 of the fixtures is disabled.
    publish(post("hidden-work", 2));
    const auto hidden = get("/api/v1/journal/hidden-work", {});
    EXPECT_TRUE(hidden["item"].isNull()) << hidden.toStyledString();
    EXPECT_TRUE(hidden["src"].isNull());

    publish(post("gone-work", hills));
    ASSERT_EQ(
        call(drogon::Delete, fmt::format("/api/v1/item/admin/{}", hills), Json::nullValue, admin)->getStatusCode(),
        drogon::k204NoContent);
    EXPECT_TRUE(get("/api/v1/journal/gone-work", {})["item"].isNull());
}

TEST_F(JournalTest, OnlyAdminsChangeTheJournal) {
    EXPECT_EQ(call(drogon::Post, "/api/v1/journal/admin", post("mine", harbor))->getStatusCode(),
              drogon::k403Forbidden);

    const auto path = fmt::format("/api/v1/journal/admin/{}", publish(post("mine", harbor))["id"].asInt());
    EXPECT_EQ(call(drogon::Delete, path)->getStatusCode(), drogon::k403Forbidden);
    EXPECT_EQ(call(drogon::Delete, path, Json::nullValue, admin)->getStatusCode(), drogon::k204NoContent);
    EXPECT_EQ(call(drogon::Get, "/api/v1/journal/mine")->getStatusCode(), drogon::k404NotFound);
}

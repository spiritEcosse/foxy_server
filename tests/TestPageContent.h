#pragma once

#include "TestItemDetails.h"

// Page templates, sections and footer navigation. Fixtures hold the live page1 and the draft page2.
class PageContentTest : public ItemDetailsTest {
public:
    void TearDown() override {
        for(const int id: pages) {
            call(drogon::Delete, fmt::format("/api/v1/page/admin/{}", id), Json::nullValue, admin);
        }
        ItemDetailsTest::TearDown();
    }

    static Json::Value minimalPage(const std::string &slug) {
        Json::Value body;
        body["title"] = "Shipping";
        body["slug"] = slug;
        return body;
    }

    static Json::Value section(const std::string &heading, const std::string &text) {
        Json::Value result;
        result["heading"] = heading;
        result["body"] = text;
        return result;
    }

    static Json::Value content() {
        Json::Value body;
        body["template"] = "policy";
        body["eyebrow"] = "Studio policy";
        body["intro"] = "How a painting travels";
        body["sections"].append(section("Crating", "Each work is crated — \"by hand\"."));
        body["sections"].append(section("", "It's insured; C:\\studio keeps the {papers}."));
        body["pull_quote"] = "Go, and the Lord be with you";
        body["in_footer"] = true;
        body["nav_label"] = "Delivery";
        body["meta_title"] = "Shipping | FaithFishArt";
        body["focus_keyword"] = "art shipping";
        return body;
    }

    static Json::Value with(Json::Value body, const Json::Value &extra) {
        for(const auto &key: extra.getMemberNames())
            body[key] = extra[key];
        return body;
    }

    Json::Value createPage(const Json::Value &body) {
        const auto resp = call(drogon::Post, "/api/v1/page/admin", body, admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created) << body.toStyledString();
        const auto json = resp->getJsonObject();
        if(!json)
            return {};
        pages.push_back((*json)["id"].asInt());
        return *json;
    }

    std::vector<int> pages;
};

TEST_F(PageContentTest, ContentIsSavedInOrderAndReadByAdmin) {
    auto body = with(minimalPage("content-admin"), content());
    body["enabled"] = true;
    const auto page = createPage(body);
    expectValues(page, content());

    expectValues(read(fmt::format("/api/v1/page/admin/{}", page["id"].asInt())), content());
}

TEST_F(PageContentTest, TitleAndSlugAreEnough) {
    const auto first = createPage(minimalPage("content-minimal"));
    createPage(minimalPage("content-minimal-too"));

    EXPECT_EQ(first["template"].asString(), "standard");
    EXPECT_TRUE(first["sections"].isArray());
    EXPECT_TRUE(first["sections"].empty());
    EXPECT_FALSE(first["in_footer"].asBool());
    EXPECT_FALSE(first["enabled"].asBool()) << "a new page is a draft unless the request says otherwise";
    ASSERT_TRUE(first.isMember("canonical_url"));
    EXPECT_TRUE(first["canonical_url"].isNull());
}

TEST_F(PageContentTest, PublicSeesContentButNotFocusKeyword) {
    auto body = with(minimalPage("content-public"), content());
    body["enabled"] = true;
    createPage(body);
    auto expected = content();
    expected.removeMember("focus_keyword");

    const auto page = read("/api/v1/page/content-public", "");

    expectValues(page, expected);
    EXPECT_FALSE(page.isMember("focus_keyword"));
}

TEST_F(PageContentTest, DraftIsHiddenFromThePublic) {
    const int id = createPage(minimalPage("content-draft"))["id"].asInt();

    for(const auto &path: {std::string("/api/v1/page/content-draft"),
                           fmt::format("/api/v1/page/{}", id),
                           std::string("/api/v1/page/page2")}) {
        EXPECT_EQ(call(drogon::Get, path, Json::nullValue, "")->getStatusCode(), drogon::k404NotFound) << path;
    }
    EXPECT_EQ(read(fmt::format("/api/v1/page/admin/{}", id))["title"].asString(), "Shipping");
}

TEST_F(PageContentTest, FooterListsLivePagesThatAskForIt) {
    auto live = with(minimalPage("content-footer"), content());
    live["enabled"] = true;
    const int shown = createPage(live)["id"].asInt();
    createPage(with(minimalPage("content-footer-draft"), content()));

    const auto footer = read("/api/v1/page?in_footer=true", "");
    ASSERT_EQ(footer["data"].size(), 1U) << footer.toStyledString();
    const auto &row = footer["data"][0];
    EXPECT_EQ(row["id"].asInt(), shown);
    EXPECT_EQ(row["slug"].asString(), "content-footer");
    EXPECT_EQ(row["title"].asString(), "Shipping");
    EXPECT_EQ(row["nav_label"].asString(), "Delivery");
    EXPECT_EQ(footer["total"].asInt(), 1);
    EXPECT_FALSE(row.isMember("focus_keyword"));
    EXPECT_FALSE(row.isMember("sections"));

    const auto all = read("/api/v1/page", "");
    EXPECT_EQ(all["total"].asInt(), 2) << "page1 and the live page made here";
    EXPECT_EQ(all.toStyledString().find("content-footer-draft"), std::string::npos);
}

TEST_F(PageContentTest, WrongTemplateOrSectionsAreRejected) {
    Json::Value notAList = "text";
    Json::Value notObjects(Json::arrayValue);
    notObjects.append("text");
    Json::Value notText(Json::arrayValue);
    notText.append(section("Heading", "Body"));
    notText[0]["body"] = 1;
    const std::vector<std::pair<const char *, Json::Value>> wrong = {{"template", "gallery"},
                                                                     {"sections", notAList},
                                                                     {"sections", notObjects},
                                                                     {"sections", notText}};

    for(const auto &[field, value]: wrong) {
        auto body = minimalPage("content-rejected");
        body[field] = value;
        const auto resp = call(drogon::Post, "/api/v1/page/admin", body, admin);
        ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest) << field << " " << value.toStyledString();
        EXPECT_TRUE((*resp->getJsonObject()).isMember(field)) << field;
    }
}

TEST_F(PageContentTest, UpdateKeepsWhatItDoesNotMentionAndClearsWhatItEmpties) {
    auto body = with(minimalPage("content-kept"), content());
    body["enabled"] = true;
    body["description"] = "Kept description";
    body["canonical_url"] = "https://example.com/shipping";
    const int id = createPage(body)["id"].asInt();
    const auto path = fmt::format("/api/v1/page/admin/{}", id);

    auto update = minimalPage("content-kept");
    update["title"] = "Delivery";
    ASSERT_EQ(call(drogon::Put, path, update, admin)->getStatusCode(), drogon::k200OK);
    auto page = read(path);
    EXPECT_EQ(page["title"].asString(), "Delivery");
    expectValues(page, content());
    EXPECT_EQ(page["description"].asString(), "Kept description");
    EXPECT_EQ(page["canonical_url"].asString(), "https://example.com/shipping");
    EXPECT_TRUE(page["enabled"].asBool());

    update["sections"] = Json::arrayValue;
    update["eyebrow"] = "";
    update["canonical_url"] = "";
    update["in_footer"] = false;
    ASSERT_EQ(call(drogon::Put, path, update, admin)->getStatusCode(), drogon::k200OK);
    page = read(path);
    EXPECT_TRUE(page["sections"].empty());
    EXPECT_EQ(page["eyebrow"].asString(), "");
    EXPECT_TRUE(page["canonical_url"].isNull());
    EXPECT_FALSE(page["in_footer"].asBool());
    EXPECT_EQ(page["intro"].asString(), "How a painting travels");
}

// A missing value is written as SQL NULL; the same letters sent as text are a value like any other (#219).
TEST_F(PageContentTest, TheTextNullIsCreatedAsText) {
    auto body = minimalPage("content-null-created");
    body["canonical_url"] = "Null";
    const auto path = fmt::format("/api/v1/page/admin/{}", createPage(body)["id"].asInt());
    const auto nullable = read(path);
    ASSERT_TRUE(nullable["canonical_url"].isString()) << nullable.toStyledString();
    EXPECT_EQ(nullable["canonical_url"].asString(), "Null");

    body = minimalPage("content-null-title");
    body["title"] = "Null";
    EXPECT_EQ(createPage(body)["title"].asString(), "Null");
}

TEST_F(PageContentTest, TheTextNullIsUpdatedAsText) {
    const auto *const slug = "content-null-updated";
    const auto path = fmt::format("/api/v1/page/admin/{}", createPage(minimalPage(slug))["id"].asInt());

    auto update = minimalPage(slug);
    update["canonical_url"] = "Null";
    ASSERT_EQ(call(drogon::Put, path, update, admin)->getStatusCode(), drogon::k200OK);
    const auto page = read(path);
    ASSERT_TRUE(page["canonical_url"].isString()) << page.toStyledString();
    EXPECT_EQ(page["canonical_url"].asString(), "Null");

    update["title"] = "Null";
    ASSERT_EQ(call(drogon::Put, path, update, admin)->getStatusCode(), drogon::k200OK);
    EXPECT_EQ(read(path)["title"].asString(), "Null");
}

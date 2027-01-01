#pragma once

#include "BaseTestClass.h"
#include "controllers/Collection.h"

#include <gtest/gtest.h>

class CollectionControllerTest : public BaseTestClass<CollectionControllerTest, api::v1::Collection> {
    static std::string imageUrl(const std::string_view path) {
        return fmt::format("https://{}/{}", api::v1::getEnv("APP_CLOUD_NAME", ""), path);
    }

    static void setContent(Json::Value &collection,
                           const std::string &tagline,
                           const std::string &themeHeading,
                           const std::string &themeBody,
                           const std::string &scriptureQuote,
                           const std::string &image) {
        collection["tagline"] = tagline;
        collection["theme_heading"] = themeHeading;
        collection["theme_body"] = themeBody;
        collection["scripture_quote"] = scriptureQuote;
        collection["image"] = image;
    }

    static void setFirstContent(Json::Value &collection) {
        setContent(collection,
                   "Tagline 1",
                   "Theme heading 1",
                   "Theme body 1",
                   "The Lord's quote 1",
                   imageUrl("collections/image1.jpg"));
    }

    static Json::Value collectionItem(const int id, const bool enabled) {
        Json::Value item;
        item["id"] = id;
        item["title"] = fmt::format("Item{}", id);
        item["slug"] = fmt::format("item{}", id);
        item["description"] = fmt::format("Description{}", id);
        item["meta_description"] = fmt::format("Meta{}", id);
        item["price"] = 100.0 * id;
        item["shipping_profile_id"] = id;
        item["enabled"] = enabled;
        item["src"] = fmt::format("media{}.png", id);
        item["alt"] = fmt::format("Alt {}", id);
        return item;
    }

    void setupExpectedValues() override {
        optionalKeys = {"meta_description",
                        "tagline",
                        "theme_heading",
                        "theme_body",
                        "scripture_quote",
                        "image",
                        "meta_title",
                        "focus_keyword"};
        expectedValues["meta_title"] = "mock meta title";
        expectedValues["focus_keyword"] = "mock focus keyword";
        setContent(expectedValues,
                   "mock tagline",
                   "mock theme heading",
                   "mock theme body",
                   "the Lord's mock quote",
                   imageUrl("collections/mock.jpg"));
        expectedValues["title"] = "mock title";
        expectedValues["slug"] = "mock-slug";
        expectedValues["description"] = "mock description";
        expectedValues["meta_description"] = "mock meta description";
        expectedValues["enabled"] = true;
    }

    void setupUpdatedValues() override {
        setContent(updatedValues,
                   "new mock tagline",
                   "new mock theme heading",
                   "new mock theme body",
                   "the Lord's new quote",
                   imageUrl("collections/new.jpg"));
        updatedValues["meta_title"] = "new mock meta title";
        updatedValues["focus_keyword"] = "new mock focus keyword";
        updatedValues["title"] = "new mock title";
        updatedValues["slug"] = "new-mock-slug";
        updatedValues["description"] = "new mock description";
        updatedValues["meta_description"] = "new mock meta description";
        updatedValues["enabled"] = false;
    }

    void setupGetOneValues() override {
        getOneValues["id"] = 1;
        getOneValues["title"] = "Collection1";
        getOneValues["slug"] = "collection1";
        getOneValues["description"] = "Collection description 1";
        getOneValues["meta_description"] = "Collection meta 1";
        getOneValues["enabled"] = true;

        setFirstContent(getOneValues);
        getOneValues["meta_title"] = "Collection meta title 1";
        getOneValues["cover"] = imageUrl("collections/image1.jpg");
        getOneValues["items_count"] = 1;

        // collection1 holds item 1 and item 2, but item 2 is disabled, so the public sees only item 1.
        getOneValues["items"].append(collectionItem(1, true));
    }

    void setupGetOneAdmin() override {
        setupGetOneValues();
        getOneAdminValues = getOneValues;
        getOneAdminValues["focus_keyword"] = "collection focus 1";
        getOneAdminValues["items"].append(collectionItem(2, false));
        getOneAdminValues["items_count"] = 2;
    }

    void setupGetListValues() override {
        Json::Value data = Json::arrayValue;

        // Only enabled collections are listed publicly (Collection2 is disabled)
        Json::Value collection;
        collection["id"] = 1;
        collection["title"] = "Collection1";
        collection["slug"] = "collection1";
        collection["description"] = "Collection description 1";
        collection["meta_description"] = "Collection meta 1";
        collection["enabled"] = true;
        setFirstContent(collection);
        collection["meta_title"] = "Collection meta title 1";
        collection["cover"] = imageUrl("collections/image1.jpg");
        collection["items_count"] = 1;

        data.append(collection);

        getListValues["_page"] = 1;
        getListValues["total"] = 1;
        getListValues["data"] = data;
    }

    static Json::Value disabledCollection() {
        Json::Value collection;
        collection["id"] = 2;
        collection["title"] = "Collection2";
        collection["slug"] = "collection2";
        collection["description"] = "Collection description 2";
        collection["meta_description"] = "Collection meta 2";
        collection["enabled"] = false;
        setContent(collection, "", "", "", "", "");
        collection["cover"] = imageUrl("media1.png");
        collection["items_count"] = 1;
        return collection;
    }

    void createWithBody(const Json::Value &body) {
        req->setBody(body.toStyledString());
        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                const auto dbClient = drogon::app().getFastDbClient("default");
                *dbClient << "BEGIN";
                controller.createItem(*reqPtr, createCallback(promise, dbClient));
            });
        }).get();
    }

    using Callback = std::function<void(const drogon::HttpResponsePtr &)>;

    // Changes the fixtures, sends one request and rolls the changes back.
    Json::Value responseAfter(const std::vector<std::string> &statements,
                              const std::function<void(Callback &&)> &send) {
        const auto promise = std::make_shared<std::promise<drogon::HttpResponsePtr>>();
        auto future = promise->get_future();
        drogon::app().getLoop()->queueInLoop([&statements, &send, promise]() {
            const auto dbClient = drogon::app().getFastDbClient("default");
            *dbClient << "BEGIN";
            for(const auto &statement: statements) {
                *dbClient << statement >> [](const drogon::orm::Result &) {} >>
                    [](const drogon::orm::DrogonDbException &e) {
                        ADD_FAILURE() << e.base().what();
                    };
            }
            send([dbClient, promise](const drogon::HttpResponsePtr &resp) {
                *dbClient << "ROLLBACK;";
                promise->set_value(resp);
            });
        });
        const auto resp = future.get();
        EXPECT_EQ(resp->getStatusCode(), drogon::k200OK);
        return resp->getStatusCode() == drogon::k200OK ? *resp->getJsonObject() : Json::Value();
    }

    // collection1 without an image of its own, its first work hidden, and the second with a picture sorted first.
    static std::vector<std::string> hiddenFirstWork() {
        return {"UPDATE collection SET image = '' WHERE id = 1",
                "UPDATE item SET enabled = (id = 2)",
                "INSERT INTO media (src, item_id, sort, type, content_type) "
                "VALUES ('item2-first.png', 2, 1, 'image', 'image/png')"};
    }

public:
    void testPublicDetailCoverSkipsHiddenWorks() {
        const auto response = responseAfter(hiddenFirstWork(), [this](Callback &&callback) {
            controller.getOne(*reqPtr, std::move(callback), "collection1");
        });

        auto item = collectionItem(2, true);
        item["src"] = "item2-first.png";
        item["alt"] = "";
        Json::Value expected;
        expected["image"] = "";
        expected["cover"] = imageUrl("item2-first.png");
        expected["items_count"] = 1;
        expected["items"].append(item);
        checkJsonValue(response, expected);
    }

    void testPublicListCoverSkipsHiddenWorks() {
        const auto response = responseAfter(hiddenFirstWork(), [this](Callback &&callback) {
            controller.getList(*reqPtr, std::move(callback));
        });

        EXPECT_EQ(response["data"][0]["cover"].asString(), imageUrl("item2-first.png"));
        EXPECT_EQ(response["data"][0]["items_count"].asInt(), 1);
    }

    void testNoPictureAtAll() {
        const auto response =
            responseAfter({"DELETE FROM media WHERE item_id = 1 AND type = 'image'"}, [this](Callback &&callback) {
                controller.getOneAdmin(*reqPtr, std::move(callback), "2");
            });

        EXPECT_EQ(response["cover"], Json::Value(""));
        EXPECT_EQ(response["items"][0]["src"], Json::Value(""));
        EXPECT_EQ(response["items"][0]["alt"], Json::Value(""));
    }

    // checkJsonValue ignores keys it does not expect, so a key that must not be there needs its own check.
    void testPublicHasNoFocusKeyword() {
        const auto detail = responseAfter({}, [this](Callback &&callback) {
            controller.getOne(*reqPtr, std::move(callback), "collection1");
        });
        const auto list = responseAfter({}, [this](Callback &&callback) {
            controller.getList(*reqPtr, std::move(callback));
        });

        EXPECT_EQ(detail.toStyledString().find("focus_keyword"), std::string::npos);
        EXPECT_EQ(list.toStyledString().find("focus_keyword"), std::string::npos);
        EXPECT_EQ(list["data"][0]["meta_title"].asString(), "Collection meta title 1");
    }

    // A client that knows nothing of the new fields still creates a collection; they are stored empty.
    void testCreateWithoutContent201() {
        setupExpectedValues();
        Json::Value body = expectedValues;
        for(const auto &key: optionalKeys) {
            body.removeMember(key);
        }
        setContent(expectedValues, "", "", "", "", "");
        expectedValues["meta_description"] = "";
        expectedValues["meta_title"] = "";
        expectedValues["focus_keyword"] = "";
        createWithBody(body);
    }

    // The image is stored as a path, like media.src, and read back as a URL.
    void testCreateWithImagePath201() {
        setupExpectedValues();
        Json::Value body = expectedValues;
        body["image"] = "collections/mock.jpg";
        createWithBody(body);
    }

    void testGetOneDisabled404() {
        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                controller.getOne(*reqPtr, getOneCallback(promise, drogon::k404NotFound), "collection2");
            });
        }).get();
    }

    void testGetOneAdminDisabled200() {
        getOneAdminValues = disabledCollection();
        getOneAdminValues["items"].append(collectionItem(1, true));

        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                controller.getOneAdmin(*reqPtr, getOneAdminCallback(promise), "2");
            });
        }).get();
    }

    void testGetListAdmin200() {
        setupGetListValues();
        Json::Value data = Json::arrayValue;
        data.append(disabledCollection());
        data.append(getListValues["data"][0]);
        data[1]["items_count"] = 2;
        getListValues["total"] = 1;
        getListValues["data"] = data;

        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                controller.getListAdmin(*reqPtr, getListCallback(promise));
            });
        }).get();
    }

    // Public getOne is slug-only: invoke with the slug, not a numeric id.
    void testGetOneBySlug200() {
        setupGetOneValues();
        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                controller.getOne(*reqPtr, getOneCallback(promise), "collection1");
            });
        }).get();
    }

    // A numeric id must NOT resolve publicly — it returns 404.
    void testGetOneByNumericId404() {
        runAsyncTest<void>([this](auto promise) {
            drogon::app().getLoop()->queueInLoop([this, promise]() {
                controller.getOne(*reqPtr, getOneCallback(promise, drogon::k404NotFound), "1");
            });
        }).get();
    }
};

TEST_F(CollectionControllerTest, Create200) {
    testCreate200();
}

TEST_F(CollectionControllerTest, EmptyBody400) {
    testEmptyBody400();
}

TEST_F(CollectionControllerTest, RequiredFields400) {
    testRequiredFields400();
}

TEST_F(CollectionControllerTest, Delete204) {
    testDelete204();
}

TEST_F(CollectionControllerTest, Update200) {
    testUpdate200();
}

TEST_F(CollectionControllerTest, GetOneBySlug200) {
    testGetOneBySlug200();
}

TEST_F(CollectionControllerTest, GetOneByNumericId404) {
    testGetOneByNumericId404();
}

TEST_F(CollectionControllerTest, GetList200) {
    testGetList200();
}

TEST_F(CollectionControllerTest, CreateWithoutContent201) {
    testCreateWithoutContent201();
}

TEST_F(CollectionControllerTest, CreateWithImagePath201) {
    testCreateWithImagePath201();
}

TEST_F(CollectionControllerTest, GetOneDisabled404) {
    testGetOneDisabled404();
}

TEST_F(CollectionControllerTest, GetOneAdmin200) {
    testGetOneAdmin200();
}

TEST_F(CollectionControllerTest, GetOneAdminDisabled200) {
    testGetOneAdminDisabled200();
}

TEST_F(CollectionControllerTest, GetListAdmin200) {
    testGetListAdmin200();
}

TEST_F(CollectionControllerTest, PublicDetailCoverSkipsHiddenWorks) {
    testPublicDetailCoverSkipsHiddenWorks();
}

TEST_F(CollectionControllerTest, PublicListCoverSkipsHiddenWorks) {
    testPublicListCoverSkipsHiddenWorks();
}

TEST_F(CollectionControllerTest, NoPictureAtAll) {
    testNoPictureAtAll();
}

TEST_F(CollectionControllerTest, PublicHasNoFocusKeyword) {
    testPublicHasNoFocusKeyword();
}

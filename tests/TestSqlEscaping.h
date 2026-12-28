#pragma once

#include "controllers/Collection.h"
#include "controllers/Item.h"
#include "models/CollectionModel.h"
#include "orm/QuerySet.h"

#include <future>
#include <gtest/gtest.h>

namespace {
    // A value that turns "slug = '...'" into an always-true condition when quotes are not escaped.
    constexpr auto kQuoteBreakingValue = "no-such-slug' OR '1'='1";

    template<class Controller>
    drogon::HttpStatusCode getOneStatus(const Controller &controller, std::string value) {
        auto promise = std::make_shared<std::promise<drogon::HttpStatusCode>>();
        auto future = promise->get_future();
        drogon::app().getLoop()->queueInLoop([&controller, promise, value = std::move(value)]() mutable {
            controller.getOne(
                drogon::HttpRequest::newHttpRequest(),
                [promise](const drogon::HttpResponsePtr &resp) {
                    promise->set_value(resp->getStatusCode());
                },
                std::move(value));
        });
        return future.get();
    }
}

TEST(SqlEscapingTest, WhereClauseEscapesSingleQuotes) {
    const api::v1::WhereClause clause(&api::v1::CollectionModel::Field::slug, std::string("a'b"));

    EXPECT_TRUE(clause.serialize().ends_with("= 'a''b'")) << clause.serialize();
}

TEST(SqlEscapingTest, ItemSlugIsTreatedAsData) {
    const api::v1::Item controller;

    EXPECT_EQ(getOneStatus(controller, kQuoteBreakingValue), drogon::k404NotFound);
}

TEST(SqlEscapingTest, CollectionSlugIsTreatedAsData) {
    const api::v1::Collection controller;

    EXPECT_EQ(getOneStatus(controller, kQuoteBreakingValue), drogon::k404NotFound);
}

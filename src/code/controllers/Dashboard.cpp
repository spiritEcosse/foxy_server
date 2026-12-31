#include "controllers/Dashboard.h"
#include "utils/config.h"
#include <fmt/format.h>

using namespace api::v1;

namespace {
    // Money that stayed with the studio: everything but what was given back or never completed.
    std::string paidStatuses() {
        return fmt::format("status NOT IN ('{}', '{}', '{}')",
                           OrderStatus::refunded,
                           OrderStatus::returned,
                           OrderStatus::cancelled);
    }

    // The orders that match, with the buyer, the place and the works of each.
    std::string sqlOrders() {
        return R"(SELECT "order".id, "order".number, "order".created_at, "order".status, "order".total, )"
               R"(concat_ws(' ', buyer.first_name, buyer.last_name) AS name, )"
               R"(address.city, country.title AS country, )"
               R"((SELECT COALESCE(sum(quantity), 0) FROM basket_item )"
               R"(WHERE basket_item.basket_id = "order".basket_id) AS works )"
               R"(FROM "order" )"
               R"(LEFT JOIN "user" AS buyer ON buyer.id = "order".user_id )"
               R"(LEFT JOIN address ON address.id = "order".address_id )"
               R"(LEFT JOIN country ON country.id = address.country_id)";
    }

    std::string sqlDashboard() {
        constexpr int recentOrders = 6;
        // The first image of the first work of an order.
        const auto image = fmt::format(R"((SELECT format_src(media.src, '{}') FROM basket_item )"
                                       R"(JOIN media ON media.item_id = basket_item.item_id AND media.type = 'image' )"
                                       R"(WHERE basket_item.basket_id = "order".basket_id )"
                                       R"(ORDER BY basket_item.id, media.sort, media.id LIMIT 1))",
                                       getEnv("APP_CLOUD_NAME"));
        const auto queue = fmt::format(R"(SELECT orders.*, {} AS src FROM ({}) AS orders )"
                                       R"(JOIN "order" ON "order".id = orders.id WHERE "order".status IN ('{}', '{}'))",
                                       image,
                                       sqlOrders(),
                                       OrderStatus::confirmed,
                                       OrderStatus::crating);

        return fmt::format(
            R"(WITH paid AS (SELECT total, basket_id FROM "order" WHERE {paid}), )"
            R"(sold AS (SELECT basket_item.item_id, basket_item.quantity FROM basket_item )"
            R"(JOIN paid ON paid.basket_id = basket_item.basket_id) )"
            R"(SELECT json_build_object()"
            R"('revenue', (SELECT COALESCE(sum(total), 0) FROM paid), )"
            R"('average_order', (SELECT COALESCE(round(avg(total)), 0) FROM paid), )"
            R"('orders', (SELECT count(*) FROM "order"), )"
            R"('pieces_sold', (SELECT COALESCE(sum(quantity), 0) FROM sold), )"
            R"('items', (SELECT count(*) FROM item), )"
            R"('to_fulfill', (SELECT count(*) FROM "order" WHERE status IN ('{confirmed}', '{crating}')), )"
            R"('in_transit', (SELECT count(*) FROM "order" WHERE status = '{transit}'), )"
            R"('fulfillment_queue', (SELECT COALESCE(json_agg(queue ORDER BY queue.created_at, queue.id), '[]') )"
            R"(FROM ({queue}) AS queue), )"
            R"('recent_orders', (SELECT COALESCE(json_agg(recent ORDER BY recent.created_at DESC, recent.id DESC), '[]') )"
            R"(FROM ({orders} ORDER BY "order".created_at DESC, "order".id DESC LIMIT {limit}) AS recent), )"
            R"('top_collections', (SELECT COALESCE(json_agg(top ORDER BY top.sold DESC, top.id), '[]') FROM )"
            R"((SELECT collection.id, collection.title, collection.slug, COALESCE(sum(sold.quantity), 0) AS sold )"
            R"(FROM collection )"
            R"(LEFT JOIN collection_item ON collection_item.collection_id = collection.id )"
            R"(LEFT JOIN sold ON sold.item_id = collection_item.item_id )"
            R"(GROUP BY collection.id) AS top)))",
            fmt::arg("paid", paidStatuses()),
            fmt::arg("confirmed", OrderStatus::confirmed),
            fmt::arg("crating", OrderStatus::crating),
            fmt::arg("transit", OrderStatus::transit),
            fmt::arg("queue", queue),
            fmt::arg("orders", sqlOrders()),
            fmt::arg("limit", recentOrders));
    }
}  // namespace

void Dashboard::getOneAdmin(const drogon::HttpRequestPtr &,
                            std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    executeSqlQuery(callbackPtr, sqlDashboard());
}

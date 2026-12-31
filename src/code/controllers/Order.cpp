#include "controllers/Order.h"
#include "utils/request/Request.h"
#include "orm/QuerySet.h"
#include "models/BasketItemModel.h"
#include "models/ItemModel.h"
#include "models/AddressModel.h"
#include "models/UserModel.h"
#include <fmt/format.h>

using namespace api::v1;

void Order::createOwnOrder(const drogon::HttpRequestPtr &req,
                           std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const int userId = currentUser(req, callbackPtr);
    if(!userId)
        return;
    const auto json = body(req, callbackPtr);
    if(!json)
        return;
    Claims claims;
    if(!claim(*json, userId, claims))
        return respond(callbackPtr, drogon::k400BadRequest);

    const int basketId = (*json)["basket_id"].isInt() ? (*json)["basket_id"].asInt() : 0;
    const int addressId = (*json)["address_id"].isInt() ? (*json)["address_id"].asInt() : 0;
    Json::Value missing;
    if(!basketId)
        missing["basket_id"] = "basket_id is required";
    if(!addressId)
        missing["address_id"] = "address_id is required";
    if(!missing.empty()) {
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(missing));
        resp->setStatusCode(drogon::k400BadRequest);
        (*callbackPtr)(resp);
        return;
    }

    const auto unavailable = fmt::format("SELECT item.id FROM basket_item AS line JOIN item ON item.id = line.item_id "
                                         "WHERE line.basket_id = {} AND item.availability <> 'available'",
                                         basketId);

    // One statement: the prices of the basket are brought up to date and the order is summed from them.
    // Nothing is inserted, and the answer is 404, for an empty basket or without financial details.
    auto query = fmt::format(R"(
        WITH priced AS (
            UPDATE basket_item SET price = item.price FROM item
            WHERE item.id = basket_item.item_id AND basket_item.basket_id = {0} AND NOT EXISTS ({5})
            RETURNING basket_item.price * basket_item.quantity AS amount
        ), rate AS (
            SELECT tax_rate FROM financial_details ORDER BY updated_at DESC, id DESC LIMIT 1
        ), sums AS (
            SELECT SUM(amount) AS net, tax_rate, ROUND(SUM(amount) * tax_rate, 2) AS taxes
            FROM priced CROSS JOIN rate GROUP BY tax_rate
        )
        INSERT INTO "order" (status, basket_id, total, total_ex_taxes, tax_rate, taxes, user_id, address_id, returned)
        SELECT '{1}', {0}, net + taxes, net, tax_rate, taxes, {2}, {3}, false FROM sums
        RETURNING json_build_object({4}))",
                             basketId,
                             OrderStatus::confirmed,
                             userId,
                             addressId,
                             OrderModel().fieldsJsonObject(),
                             unavailable);

    auto check = fmt::format("SELECT COALESCE(json_agg(ids.id ORDER BY ids.id), '[]') FROM ({}) AS ids", unavailable);

    whenOwned(callbackPtr, userId, claims, [this, callbackPtr, check = std::move(check), query = std::move(query)] {
        executeSqlQuery(callbackPtr, check, [this, query](const drogon::orm::Result &found, const auto &checkedPtr) {
            auto ids = found[0][0].template as<Json::Value>();
            if(!ids.empty()) {
                Json::Value error;
                error["error"] = "Only available items can be ordered";
                error["item_ids"] = std::move(ids);
                const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
                resp->setStatusCode(drogon::k409Conflict);
                (*checkedPtr)(resp);
                return;
            }
            executeSqlQuery(checkedPtr, query, [this](const drogon::orm::Result &r, const auto &_callbackPtr) {
                this->handleSqlResultCreating(r, _callbackPtr);
            });
        });
    });
}

void Order::updateStatus(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                         const std::string &stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const int id = parseId(stringId);
    if(!id)
        return respond(callbackPtr, drogon::k404NotFound);
    const auto json = body(req, callbackPtr);
    if(!json)
        return;

    Json::Value errors;
    const auto query = OrderModel::sqlUpdateStatus(id, *json, errors);
    if(!query) {
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(errors));
        resp->setStatusCode(drogon::k400BadRequest);
        (*callbackPtr)(resp);
        return;
    }
    executeSqlQuery(callbackPtr, *query);
}

void Order::getOneAdmin(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                        std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    const bool isInt = parseId(stringId) != 0;
    if(const auto resp = check404(req, !isInt)) {
        (*callbackPtr)(resp);
        return;
    }

    QuerySet<UserModel> qsUser(0, UserModel::tableName, false);
    qsUser.filter(&BaseModel<UserModel>::Field::id, &OrderModel::Field::userId)
        .jsonFields(UserModel().fieldsJsonObject());

    QuerySet<AddressModel> qsAddress(0, AddressModel::tableName, false);
    qsAddress.filter(&BaseModel<AddressModel>::Field::id, &OrderModel::Field::addressId)
        .jsonFields(AddressModel().fieldsJsonObject());

    QuerySet<ItemModel> qsItems(0, ItemModel::tableName, false);
    qsItems.join<BasketItemModel>()
        .filter(&BasketItemModel::Field::basketId, &OrderModel::Field::basketId)
        .functions(Function(fmt::format("json_agg(json_build_object({}))", BasketItemModel().fieldsJsonObject())));

    QuerySet<OrderModel> qsOrder(OrderModel::tableName, true, true);
    qsOrder.filter(&BaseModel<OrderModel>::Field::id, std::move(stringId))
        .jsonFields(addExtraQuotes(OrderModel().fieldsJsonObject()))
        .functions(Function(addExtraQuotes(fmt::format(R"(
             'items', COALESCE(({}),'[]'::json),
             'user', ({}),
             'address', ({})
         )",
                                                       qsItems.buildSelect(),
                                                       qsUser.buildSelectOne(),
                                                       qsAddress.buildSelectOne()))))
        .order_by(&BaseModel<OrderModel>::Field::id, false);

    executeSqlQuery(callbackPtr, qsOrder.buildSelectOne());
}

void Order::getListAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto requestedLimit = listLimit(req, callback);
    if(!requestedLimit)
        return;
    const int limit = *requestedLimit;
    const int page = parsePage(req->getParameter("page"));

    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    auto qsCount = OrderModel::qsCount();
    auto qsPage = OrderModel::qsPage(page, limit);

    QuerySet<OrderModel> qs(limit, "data");
    qs.left_join<BasketItemModel>()
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit))
        .only(OrderModel::allSetFields())
        .functions(Function(
            fmt::format(R"(COUNT({}) as count_items)", BaseModel<BasketItemModel>::Field::id.getFullFieldName())))
        .order_by(&BaseModel<OrderModel>::Field::updatedAt, false)
        .order_by(&BaseModel<OrderModel>::Field::id, false)
        .group_by(&BaseModel<OrderModel>::Field::id, &BaseModel<OrderModel>::Field::updatedAt);
    const auto params = BaseCRUD().convertSafeStringMapToStdMap(req->getParameters());
    OrderModel::applyFilters(qs, qsCount, params);
    executeSqlQuery(callbackPtr, BuildComplexQueries::buildQuery(std::move(qsCount), std::move(qsPage), std::move(qs)));
}

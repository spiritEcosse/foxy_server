#include "models/OrderModel.h"
#include "models/AddressModel.h"
#include "models/ItemModel.h"
#include "models/UserModel.h"
#include "models/BasketModel.h"
#include "models/BasketItemModel.h"
#include "utils/db/StringUtils.h"
#include <fmt/format.h>

using namespace api::v1;

BaseModelImpl::JoinMap OrderModel::joinMap() {
    return {{BasketModel::tableName, {&Field::basketId, &BaseModel<BasketModel>::Field::id}},
            {ItemModel::tableName, {&Field::basketId, &BaseModel<ItemModel>::Field::id}},
            {BasketItemModel::tableName, {&Field::basketId, &BasketItemModel::Field::basketId}},
            {AddressModel::tableName, {&Field::addressId, &BaseModel<AddressModel>::Field::id}},
            {UserModel::tableName, {&Field::userId, &BaseModel<UserModel>::Field::id}}};
}

BaseModel<OrderModel>::SetMapFieldTypes OrderModel::getObjectValues() const {
    return {{&Field::status, status},
            {&Field::basketId, basketId},
            {&Field::total, total},
            {&Field::totalExTaxes, totalExTaxes},
            {&Field::taxRate, taxRate},
            {&Field::taxes, taxes},
            {&Field::userId, userId},
            {&Field::returned, returned},
            {&Field::addressId, addressId},
            {&Field::trackingCarrier, trackingCarrier},
            {&Field::trackingNumber, trackingNumber},
            {&Field::refundReference, refundReference},
            {&Field::note, note}};
}

std::optional<std::string> OrderModel::sqlUpdateStatus(const int id, const Json::Value &json, Json::Value &errors) {
    static const std::array statuses{OrderStatus::confirmed,
                                     OrderStatus::crating,
                                     OrderStatus::transit,
                                     OrderStatus::delivered,
                                     OrderStatus::refunded};

    const auto &status = json[Field::status.getFieldName()];
    if(!status.isString() || std::ranges::find(statuses, status.asString()) == statuses.end()) {
        errors[Field::status.getFieldName()] = fmt::format("status must be one of: {}", fmt::join(statuses, ", "));
        return std::nullopt;
    }
    std::string changes = fmt::format("status = '{}'", status.asString());

    for(const auto *field: {&Field::trackingCarrier, &Field::trackingNumber, &Field::refundReference, &Field::note}) {
        const auto name = field->getFieldName();
        if(!json.isMember(name)) {
            continue;
        }
        if(!json[name].isString()) {
            errors[name] = fmt::format("{} must be text", name);
            continue;
        }
        changes += fmt::format(", {} = '{}'", name, addExtraQuotes(json[name].asString()));
    }
    if(!errors.empty()) {
        return std::nullopt;
    }

    return fmt::format(R"(UPDATE "order" SET {} WHERE "order".id = {} RETURNING json_build_object({}))",
                       changes,
                       id,
                       OrderModel().fieldsJsonObject());
}

void OrderModel::applyFilters(QuerySet<OrderModel> &qs,
                              QuerySet<OrderModel> &qsCount,
                              const std::map<std::string, std::string, std::less<>> &params) {
    auto equalities = params;
    equalities.erase("status");
    BaseModel::applyFilters(qs, qsCount, equalities);

    const auto narrow = [&qs, &qsCount](const std::string &condition) {
        qs.filter(WhereClause::condition(condition));
        qsCount.filter(WhereClause::condition(condition));
    };

    if(const auto status = params.find("status"); status != params.end()) {
        if(status->second == "to_fulfill") {
            narrow(fmt::format(R"("order".status IN ('{}', '{}'))", OrderStatus::confirmed, OrderStatus::crating));
        } else {
            // Compared as text: a value that is not a status finds nothing.
            narrow(fmt::format(R"("order".status::text = '{}')", addExtraQuotes(status->second)));
        }
    }

    if(const auto query = params.find("q"); query != params.end() && !query->second.empty()) {
        narrow(fmt::format(R"("order".number ILIKE '{0}' OR EXISTS (SELECT 1 FROM "user" AS buyer )"
                           R"(WHERE buyer.id = "order".user_id AND (buyer.email ILIKE '{0}' )"
                           R"(OR concat_ws(' ', buyer.first_name, buyer.last_name) ILIKE '{0}')))",
                           likeContains(query->second)));
    }
}

std::string
OrderModel::sqlSelectList(const int page, int limit, const std::map<std::string, std::string, std::less<>> &params) {
    auto qsCount = OrderModel::qsCount();
    auto qsPage = OrderModel::qsPage(page, limit);

    QuerySet<OrderModel> qs(limit, "data");
    qs.join<BasketItemModel>()
        .only(allSetFields())
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit))
        .order_by(&BaseModel::Field::updatedAt, false)
        .order_by(&BaseModel::Field::id, false)
        .group_by(&BaseModel::Field::id,
                  &BaseModel::Field::updatedAt,
                  &Field::addressId,
                  &UserModel::Field::firstName,
                  &UserModel::Field::lastName,
                  &BaseModel<UserModel>::Field::id,
                  &BaseModel<AddressModel>::Field::id,
                  &AddressModel::Field::userId,
                  &AddressModel::Field::address,
                  &AddressModel::Field::city,
                  &AddressModel::Field::zipcode,
                  &AddressModel::Field::countryId)
        .join<AddressModel>()
        .join<UserModel>()
        .functions(Function(fmt::format(R"(json_build_object('{}', {}, '{}', {}, '{}', {}) AS user)",
                                        UserModel::Field::firstName.getFieldName(),
                                        UserModel::Field::firstName.getFullFieldName(),
                                        UserModel::Field::lastName.getFieldName(),
                                        UserModel::Field::lastName.getFullFieldName(),
                                        BaseModel<UserModel>::Field::id.getFieldName(),
                                        BaseModel<UserModel>::Field::id.getFullFieldName())),
                   Function(fmt::format(R"(json_build_object({}) AS address)", AddressModel().fieldsJsonObject())),
                   Function(fmt::format(R"(json_agg(json_build_object({})) AS basket_items)",
                                        BasketItemModel().fieldsJsonObject())));

    applyFilters(qs, qsCount, params);
    return BuildComplexQueries::buildQuery(std::move(qsCount), std::move(qsPage), std::move(qs));
}

std::string OrderModel::sqlSelectOne(const BaseField *field,
                                     std::string &&value,
                                     [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
    QuerySet<ItemModel> qsBasketItem(0, ItemModel::tableName, false);
    qsBasketItem.join<BasketItemModel>()
        .filter(&BasketItemModel::Field::itemId, &BaseModel::Field::id)
        .functions(Function(fmt::format("json_agg(json_build_object({}))", ItemModel().fieldsJsonObject())));

    QuerySet<OrderModel> qsOrder(tableName, true, true);
    qsOrder.filter(field, std::move(value))
        .jsonFields(addExtraQuotes(OrderModel().fieldsJsonObject()))
        .functions(Function(
            addExtraQuotes(fmt::format(R"( 'items', COALESCE(({}), '[]'::json))", qsBasketItem.buildSelect()))));

    return qsOrder.buildSelectOne();
}

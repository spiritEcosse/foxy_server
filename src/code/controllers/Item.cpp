#include "controllers/Item.h"
#include "utils/request/Request.h"
#include "orm/QuerySet.h"
#include "models/MediaModel.h"
#include <fmt/format.h>

using namespace api::v1;
using namespace drogon::orm;

std::map<std::string, std::string, std::less<>>
Item::convertSafeStringMapToStdMap(const drogon::SafeStringMap<std::string> &safeMap) const {
    auto params = BaseCRUD::convertSafeStringMapToStdMap(safeMap);
    // The base class drops "sort"; the item lists are ordered by it.
    if(const auto sort = safeMap.find("sort"); sort != safeMap.end()) {
        params["sort"] = sort->second;
    }
    return params;
}

void Item::getList(const drogon::HttpRequestPtr &req,
                   std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    BaseCRUD::getList(req, std::move(callback));
}

void Item::getListAdmin(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const int page = parsePage(req->getParameter("page"));
    const int limit = parseLimit(req->getParameter("limit"), 25);

    executeSqlQuery(callbackPtr,
                    ItemModel::sqlSelectAdminList(page, limit, convertSafeStringMapToStdMap(req->getParameters())));
}

void Item::getRelated(const drogon::HttpRequestPtr &,
                      std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                      std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto &filterKey = parseId(stringId) ? &BaseModel<ItemModel>::Field::id : &ItemModel::Field::slug;
    executeSqlQuery(callbackPtr, ItemModel::sqlSelectRelated(filterKey, stringId));
}

void Item::getOne(const drogon::HttpRequestPtr &req,
                  std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                  std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    const bool isInt = parseId(stringId) != 0;
    if(const auto resp = check404(req, !isInt && ItemModel::Field::slug.empty())) {
        (*callbackPtr)(resp);
        return;
    }

    const auto &filterKey = isInt ? &BaseModel<ItemModel>::Field::id : &ItemModel::Field::slug;
    const std::string query = ItemModel().sqlSelectOne(filterKey, std::move(stringId), {});

    executeSqlQuery(callbackPtr, query);
}

void Item::getOneAdmin(const drogon::HttpRequestPtr &req,
                       std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                       std::string &&stringId) const {
    const bool isInt = parseId(stringId) != 0;
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    if(const auto resp = check404(req, !isInt)) {
        (*callbackPtr)(resp);
        return;
    }

    QuerySet<MediaModel> qsMedia(0, MediaModel::tableName, false);
    qsMedia.filter(&MediaModel::Field::itemId, &BaseModel<ItemModel>::Field::id)
        .functions(Function(
            fmt::format("json_agg(json_build_object({}) ORDER BY media.sort ASC)", MediaModel().fieldsJsonObject())));

    QuerySet<ItemModel> qsItem(ItemModel::tableName, true, true);
    qsItem.filter(&BaseModel<ItemModel>::Field::id, std::move(stringId))
        .jsonFields(addExtraQuotes(ItemModel().writtenJsonObject()))
        .functions(
            Function(addExtraQuotes(fmt::format(R"('media', COALESCE(({}), '[]'::json))", qsMedia.buildSelect()))),
            Function(addExtraQuotes(ItemModel::collectionsJson(false))));

    executeSqlQuery(callbackPtr, qsItem.buildSelectOne());
}
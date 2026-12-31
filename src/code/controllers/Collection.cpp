#include "controllers/Collection.h"
#include "utils/request/Request.h"
#include "orm/QuerySet.h"
#include "models/ItemModel.h"
#include "models/CollectionItemModel.h"
#include "utils/config.h"

using namespace api::v1;
using namespace drogon::orm;

void Collection::getOne(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                        std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    // Public access is slug-only: reject numeric ids so collections cannot be probed by sequential id.
    if(const auto resp = check404(req, parseId(stringId) != 0)) {
        (*callbackPtr)(resp);
        return;
    }

    const std::string query = CollectionModel().sqlSelectPublic(std::move(stringId));
    executeSqlQuery(callbackPtr, query);
}

void Collection::getListAdmin(const drogon::HttpRequestPtr &req,
                              std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const int page = parsePage(req->getParameter("page"));
    int limit = parseLimit(req->getParameter("limit"), 25);
    auto qsPage = CollectionModel::qsPage(page, limit);

    auto qs = CollectionModel::qsData(qsPage.alias(), limit, false);

    executeSqlQuery(callbackPtr,
                    BuildComplexQueries::buildQuery(CollectionModel::qsCount(), std::move(qsPage), std::move(qs)));
}

void Collection::getOneAdmin(const drogon::HttpRequestPtr &req,
                             std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                             std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    if(const auto resp = check404(req, !parseId(stringId))) {
        (*callbackPtr)(resp);
        return;
    }

    const std::string query =
        CollectionModel().sqlSelectOne(&BaseModel<CollectionModel>::Field::id, std::move(stringId), {});
    executeSqlQuery(callbackPtr, query);
}

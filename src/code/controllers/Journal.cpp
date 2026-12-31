#include "controllers/Journal.h"
#include "utils/request/Request.h"

using namespace api::v1;

void Journal::getPublicOne(const drogon::HttpRequestPtr &,
                           std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                           std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto &filterKey =
        parseId(stringId) ? &BaseModel<JournalPostModel>::Field::id : &JournalPostModel::Field::slug;
    executeSqlQuery(callbackPtr, JournalPostModel().sqlSelectPublic(filterKey, std::move(stringId)));
}

void Journal::getPublicList(const drogon::HttpRequestPtr &req,
                            std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    executeSqlQuery(callbackPtr,
                    JournalPostModel::sqlSelectPublicList(parsePage(req->getParameter("page")),
                                                          parseLimit(req->getParameter("limit"), 25)));
}

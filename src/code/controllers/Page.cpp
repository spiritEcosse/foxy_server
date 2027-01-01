#include "controllers/Page.h"
#include "utils/request/Request.h"
#include <fmt/format.h>

using namespace api::v1;
using namespace drogon::orm;

void Page::getOne(const drogon::HttpRequestPtr &,
                  std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                  std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto &filterKey = parseId(stringId) ? &BaseModel<PageModel>::Field::id : &PageModel::Field::slug;
    executeSqlQuery(callbackPtr, PageModel().sqlSelectPublic(filterKey, std::move(stringId)));
}

void Page::getOneAdmin(const drogon::HttpRequestPtr &,
                       std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                       std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto &filterKey = parseId(stringId) ? &BaseModel<PageModel>::Field::id : &PageModel::Field::slug;
    executeSqlQuery(callbackPtr, PageModel().sqlSelectOne(filterKey, std::move(stringId), {}));
}

void Page::getPublicList(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    executeSqlQuery(callbackPtr,
                    PageModel::sqlSelectPublicList(parsePage(req->getParameter("page")),
                                                   parseLimit(req->getParameter("limit"), 25),
                                                   convertSafeStringMapToStdMap(req->getParameters())));
}

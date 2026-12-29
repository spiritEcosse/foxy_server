#include "controllers/Page.h"
#include "utils/request/Request.h"
#include "models/MediaModel.h"
#include <fmt/format.h>

using namespace api::v1;
using namespace drogon::orm;

void Page::getOne(const drogon::HttpRequestPtr &req,
                  std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                  std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    const bool isInt = parseId(stringId) != 0;
    if(const auto resp = check404(req, !isInt && PageModel::Field::slug.empty())) {
        (*callbackPtr)(resp);
        return;
    }

    const auto &filterKey = isInt ? &BaseModel<PageModel>::Field::id : &PageModel::Field::slug;
    const std::string query = PageModel().sqlSelectOne(filterKey, std::move(stringId), {});
    executeSqlQuery(callbackPtr, query);
}

#include "filters/CurrentUserFilter.h"
#include "filters/reject.h"

using namespace drogon;
using namespace api::v1::filters;

void CurrentUserFilter::doFilter(const HttpRequestPtr &request, FilterCallback &&fcb, FilterChainCallback &&fccb) {
    if(request->getMethod() == HttpMethod::Options)
        return fccb();

    const auto email = request->attributes()->get<std::string>("email");
    const auto callback = std::make_shared<FilterCallback>(std::move(fcb));
    if(email.empty())
        return reject(request, *callback, k403Forbidden, "Forbidden");

    drogon::app().getFastDbClient("default")->execSqlAsync(
        R"(SELECT id FROM "user" WHERE email = $1 AND status <> 'suspended')",
        [request, callback, next = std::make_shared<FilterChainCallback>(std::move(fccb))](const orm::Result &result) {
            if(result.empty())
                return reject(request, *callback, k403Forbidden, "Forbidden");
            request->attributes()->insert("user_id", result[0][0].as<int>());
            (*next)();
        },
        [request, callback](const orm::DrogonDbException &e) {
            LOG_ERROR << e.base().what();
            reject(request, *callback, k500InternalServerError, "Internal error");
        },
        email);
}

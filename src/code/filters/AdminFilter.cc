#include "filters/AdminFilter.h"
#include "cors.h"
#include "utils/jwt/JWT.h"

using namespace drogon;
using namespace api::v1::filters;

void AdminFilter::doFilter(const HttpRequestPtr &request, FilterCallback &&fcb, FilterChainCallback &&fccb) {
    if(request->getMethod() == HttpMethod::Options)
        return fccb();

    const auto reject = [request,
                         callback = std::make_shared<FilterCallback>(std::move(fcb))](const HttpStatusCode code,
                                                                                      const std::string &message) {
        Json::Value json;
        json["error"] = message;
        const auto res = HttpResponse::newHttpJsonResponse(std::move(json));
        res->setStatusCode(code);
        cors::attachCorsHeaders(request, res);
        (*callback)(res);
    };

    const auto email = request->attributes()->get<std::string>("email");
    if(email.empty() || !api::utils::jwt::JWT::isAdminAudience(request->attributes()->get<std::string>("aud")))
        return reject(k403Forbidden, "Forbidden");

    drogon::app().getFastDbClient("default")->execSqlAsync(
        R"(SELECT 1 FROM "user" WHERE email = $1 AND is_admin)",
        [reject, next = std::make_shared<FilterChainCallback>(std::move(fccb))](const orm::Result &result) {
            if(result.empty())
                return reject(k403Forbidden, "Forbidden");
            (*next)();
        },
        [reject](const orm::DrogonDbException &e) {
            LOG_ERROR << e.base().what();
            reject(k500InternalServerError, "Internal error");
        },
        email);
}

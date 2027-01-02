#include "filters/AdminFilter.h"
#include "filters/reject.h"
#include "utils/jwt/JWT.h"

using namespace drogon;
using namespace api::v1::filters;

void AdminFilter::doFilter(const HttpRequestPtr &request, FilterCallback &&fcb, FilterChainCallback &&fccb) {
    if(request->getMethod() == HttpMethod::Options)
        return fccb();

    const auto deny = [request,
                       callback = std::make_shared<FilterCallback>(std::move(fcb))](const HttpStatusCode code,
                                                                                    const std::string &message) {
        reject(request, *callback, code, message);
    };

    const auto email = request->attributes()->get<std::string>("email");
    if(email.empty() || !api::utils::jwt::JWT::isAdminAudience(request->attributes()->get<std::string>("aud")))
        return deny(k403Forbidden, "Forbidden");

    drogon::app().getFastDbClient("default")->execSqlAsync(
        R"(SELECT role = 'owner' FROM "user" WHERE email = $1 AND is_admin AND status <> 'suspended')",
        [request, deny, next = std::make_shared<FilterChainCallback>(std::move(fccb))](const orm::Result &result) {
            if(result.empty())
                return deny(k403Forbidden, "Forbidden");
            request->attributes()->insert("is_owner", result[0][0].as<bool>());
            (*next)();
        },
        [deny](const orm::DrogonDbException &e) {
            LOG_ERROR << e.base().what();
            deny(k500InternalServerError, "Internal error");
        },
        email);
}

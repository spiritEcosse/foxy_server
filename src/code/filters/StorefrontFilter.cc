#include "filters/StorefrontFilter.h"
#include "filters/reject.h"
#include "utils/jwt/JWT.h"

using namespace drogon;
using namespace api::v1::filters;

void StorefrontFilter::doFilter(const HttpRequestPtr &request, FilterCallback &&fcb, FilterChainCallback &&fccb) {
    if(request->getMethod() == HttpMethod::Options)
        return fccb();

    if(!api::utils::jwt::JWT::isStorefrontAudience(request->attributes()->get<std::string>("aud")))
        return reject(request, fcb, k403Forbidden, "Forbidden");

    fccb();
}

#include "filters/JwtGoogleFilter.h"
#include "utils/config.h"
#include <utils/jwt/JWT.h>

using namespace drogon;
using namespace api::v1;
using namespace api::v1::filters;
using namespace api::utils::jwt;

namespace {
    HttpResponsePtr errorResponse(const HttpRequestPtr &request, Json::Value body, const HttpStatusCode status) {
        const auto res = HttpResponse::newHttpJsonResponse(std::move(body));
        res->setStatusCode(status);
        if(const auto origin = request->getHeader("Origin");
           origin == getEnv("FOXY_CLIENT", "") || origin == getEnv("FOXY_ADMIN", "")) {
            res->addHeader("Access-Control-Allow-Origin", origin);
        }
        return res;
    }
}  // namespace

void JwtGoogleFilter::doFilter(const HttpRequestPtr &request, FilterCallback &&fcb, FilterChainCallback &&fccb) {
    if(request->getMethod() == HttpMethod::Options)
        return fccb();

    const std::string &token = request->getHeader("Authorization");

    if(token.length() < 7) {
        Json::Value resultJson;
        resultJson["error"] = "No header authentication!";
        resultJson["status"] = 0;
        return fcb(errorResponse(request, std::move(resultJson), k401Unauthorized));
    }

    JWT::verifyGoogleToken(token.substr(7),
                           [request,
                            fail = std::make_shared<FilterCallback>(std::move(fcb)),
                            next = std::make_shared<FilterChainCallback>(std::move(fccb))](auto tokenResult) {
                               if(!tokenResult) {
                                   auto &[status, body] = tokenResult.error();
                                   return (*fail)(errorResponse(request, std::move(body), status));
                               }
                               // AdminFilter and the handlers read the caller's identity from here.
                               request->attributes()->insert("email", (*tokenResult)["email"].asString());
                               request->attributes()->insert("aud", (*tokenResult)["aud"].asString());
                               (*next)();
                           });
}

void JwtGoogleFilter::verifyTokenAndRespond(const std::string &credentialsStr,
                                            std::shared_ptr<std::function<void(const HttpResponsePtr &)>> callbackPtr,
                                            VerifiedHandler onVerified) {
    JWT::verifyGoogleToken(
        credentialsStr,
        [callbackPtr = std::move(callbackPtr), onVerified = std::move(onVerified)](auto tokenResult) {
            if(!tokenResult) {
                const auto res = HttpResponse::newHttpJsonResponse(std::move(tokenResult.error().body));
                res->setStatusCode(tokenResult.error().status);
                return (*callbackPtr)(res);
            }
            onVerified(*tokenResult);
        });
}

#include "utils/jwt/JWT.h"
#include "utils/config.h"
#include "utils/testAuth.h"
#include <cpr/cpr.h>
#include <drogon/HttpClient.h>
#include <ranges>

using namespace api::utils::jwt;
using namespace drogon;

namespace {
    constexpr auto googleTokenInfoHost = "https://oauth2.googleapis.com";
    constexpr double googleTimeoutSeconds = 5.0;

    JWT::TokenInfoFetcher &tokenInfoFetcher() {
        static JWT::TokenInfoFetcher fetcher =
            JWT::httpTokenInfoFetcher(api::utils::test_auth::tokenInfoHost(googleTokenInfoHost), googleTimeoutSeconds);
        return fetcher;
    }

    bool isListedIn(const char *variable, const std::string &audience) {
        const auto allowed = api::v1::getEnv(variable, "");
        return !audience.empty() && std::ranges::any_of(std::views::split(allowed, ','), [&audience](auto &&id) {
            return std::string_view(id.begin(), id.end()) == audience;
        });
    }

    std::unexpected<JWT::TokenError> rejected(const HttpStatusCode status, const std::string &message) {
        Json::Value body;
        body["error"] = message;
        return std::unexpected(JWT::TokenError{status, std::move(body)});
    }
}  // namespace

bool JWT::isAdminAudience(const std::string &audience) {
    return isListedIn("FOXY_GOOGLE_ADMIN_CLIENT_IDS", audience);
}

bool JWT::isStorefrontAudience(const std::string &audience) {
    return isListedIn("FOXY_GOOGLE_CLIENT_IDS", audience);
}

JWT::TokenInfoFetcher JWT::httpTokenInfoFetcher(std::string host, const double timeoutSeconds) {
    return [host = std::move(host), timeoutSeconds](const std::string &token, TokenInfoHandler done) {
        const auto request = HttpRequest::newHttpRequest();
        request->setPathEncode(false);
        request->setPath("/tokeninfo?id_token=" + urlEncode(token));
        // A client per call: a shared one would send the requests one after another.
        const auto client = HttpClient::newHttpClient(host, trantor::EventLoop::getEventLoopOfCurrentThread());
        client->sendRequest(
            request,
            [done = std::move(done)](const ReqResult result, const HttpResponsePtr &answer) {
                cpr::Response response;
                if(result == ReqResult::Ok) {
                    response.status_code = answer->getStatusCode();
                    response.text = answer->getBody();
                } else {
                    LOG_ERROR << "Google token verification failed: " << to_string_view(result);
                }
                done(response);
            },
            timeoutSeconds);
    };
}

void JWT::setTokenInfoFetcher(TokenInfoFetcher fetcher) {
    tokenInfoFetcher() = std::move(fetcher);
}

void JWT::verifyGoogleToken(const std::string &token, VerifyHandler done) {
    tokenInfoFetcher()(token, [done = std::move(done)](const cpr::Response &response) {
        // Google not answering says nothing about the token, so the caller must not be signed out.
        if(response.status_code == 0 || response.status_code == k429TooManyRequests ||
           response.status_code >= k500InternalServerError)
            return done(rejected(k503ServiceUnavailable, "Token verification is unavailable"));

        Json::Value jsonResponse;
        parseJson(response, jsonResponse);
        if(response.status_code != k200OK)
            return done(std::unexpected(TokenError{k401Unauthorized, std::move(jsonResponse)}));

        if(!jsonResponse.isObject())
            return done(rejected(k401Unauthorized, "Token is not accepted"));
        const auto audience = jsonResponse["aud"].asString();
        if((!isStorefrontAudience(audience) && !isAdminAudience(audience)) ||
           jsonResponse["email_verified"].asString() != "true" || jsonResponse["email"].asString().empty())
            return done(rejected(k401Unauthorized, "Token is not accepted"));
        done(std::move(jsonResponse));
    });
}

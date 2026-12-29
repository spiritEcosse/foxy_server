#include "utils/jwt/JWT.h"
#include "utils/config.h"
#include <fmt/format.h>
#include <cpr/cpr.h>
#include <ranges>

using namespace api::utils::jwt;
using namespace drogon;

namespace {
    JWT::TokenInfoFetcher &tokenInfoFetcher() {
        static JWT::TokenInfoFetcher fetcher = [](const std::string &url) {
            return cpr::Get(cpr::Url(url));
        };
        return fetcher;
    }

    bool isListedIn(const char *variable, const std::string &audience) {
        const auto allowed = api::v1::getEnv(variable, "");
        return !audience.empty() && std::ranges::any_of(std::views::split(allowed, ','), [&audience](auto &&id) {
            return std::string_view(id.begin(), id.end()) == audience;
        });
    }
}  // namespace

bool JWT::isAdminAudience(const std::string &audience) {
    return isListedIn("FOXY_GOOGLE_ADMIN_CLIENT_IDS", audience);
}

void JWT::setTokenInfoFetcher(TokenInfoFetcher fetcher) {
    tokenInfoFetcher() = std::move(fetcher);
}

std::expected<Json::Value, Json::Value> JWT::verifyGoogleToken(std::string token) {
    std::string url(fmt::format("https://oauth2.googleapis.com/tokeninfo?id_token={}", urlEncode(token)));
    const cpr::Response response = tokenInfoFetcher()(url);
    Json::Value jsonResponse;
    parseJson(response, jsonResponse);
    if(response.status_code != 200)
        return std::unexpected(std::move(jsonResponse));
    const auto audience = jsonResponse["aud"].asString();
    if((!isListedIn("FOXY_GOOGLE_CLIENT_IDS", audience) && !isAdminAudience(audience)) ||
       jsonResponse["email_verified"].asString() != "true" || jsonResponse["email"].asString().empty()) {
        Json::Value error;
        error["error"] = "Token is not accepted";
        return std::unexpected(std::move(error));
    }
    return std::move(jsonResponse);
}

#include "utils/jwt/JWT.h"
#include "utils/config.h"
#include <fmt/core.h>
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

    bool isAllowedAudience(const std::string &audience) {
        const auto allowed = api::v1::getEnv("FOXY_GOOGLE_CLIENT_IDS", "");
        if(allowed.empty())
            LOG_ERROR << "FOXY_GOOGLE_CLIENT_IDS is not set, every Google token is rejected";
        return !audience.empty() && std::ranges::any_of(std::views::split(allowed, ','), [&audience](auto &&id) {
            return std::string_view(id.begin(), id.end()) == audience;
        });
    }
}  // namespace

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
    if(!isAllowedAudience(jsonResponse["aud"].asString()) || jsonResponse["email_verified"].asString() != "true" ||
       jsonResponse["email"].asString().empty()) {
        Json::Value error;
        error["error"] = "Token is not accepted";
        return std::unexpected(std::move(error));
    }
    return std::move(jsonResponse);
}

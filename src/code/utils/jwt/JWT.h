#pragma once

#include "clients/IClientImpl.h"

#include <cpr/cpr.h>
#include <drogon/drogon.h>
#include <expected>

namespace api::utils::jwt {
    class JWT final : public v1::IClientImpl {
    public:
        using TokenInfoFetcher = std::function<cpr::Response(const std::string &url)>;
        // Replaces the call to Google, so tests run without the network.
        static void setTokenInfoFetcher(TokenInfoFetcher fetcher);
        // True when the token was issued to the admin application.
        [[nodiscard]] static bool isAdminAudience(const std::string &audience);
        [[nodiscard]] static std::expected<Json::Value, Json::Value> verifyGoogleToken(std::string token);
    };
}

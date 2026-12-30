#pragma once

#include "clients/IClientImpl.h"

#include <cpr/cpr.h>
#include <drogon/drogon.h>
#include <expected>

namespace api::utils::jwt {
    class JWT final : public v1::IClientImpl {
    public:
        // Google's answer in status_code and text; status_code stays 0 when there was none.
        using TokenInfoHandler = std::function<void(const cpr::Response &response)>;
        // Must return without waiting and call done on the event loop it was called from.
        using TokenInfoFetcher = std::function<void(const std::string &token, TokenInfoHandler done)>;

        struct TokenError {
            drogon::HttpStatusCode status;
            Json::Value body;
        };

        using VerifyHandler = std::function<void(std::expected<Json::Value, TokenError>)>;

        // The fetcher that asks Google; host and timeout are parameters so tests can point it elsewhere.
        [[nodiscard]] static TokenInfoFetcher httpTokenInfoFetcher(std::string host, double timeoutSeconds);
        // Replaces the call to Google, so tests run without the network.
        static void setTokenInfoFetcher(TokenInfoFetcher fetcher);
        // True when the token was issued to the admin application.
        [[nodiscard]] static bool isAdminAudience(const std::string &audience);
        // True when the token was issued to the storefront.
        [[nodiscard]] static bool isStorefrontAudience(const std::string &audience);
        static void verifyGoogleToken(const std::string &token, VerifyHandler done);
    };
}

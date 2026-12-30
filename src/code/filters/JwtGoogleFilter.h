#pragma once

#include <drogon/drogon.h>

namespace api::v1::filters {
    class JwtGoogleFilter final : public drogon::HttpFilter<JwtGoogleFilter> {
    public:
        using VerifiedHandler = std::function<void(const Json::Value &tokenInfo)>;

        JwtGoogleFilter() = default;

        void doFilter(const drogon::HttpRequestPtr &request,
                      drogon::FilterCallback &&fcb,
                      drogon::FilterChainCallback &&fccb) override;
        // Calls onVerified for an accepted token, otherwise answers through callbackPtr.
        static void
        verifyTokenAndRespond(const std::string &credentialsStr,
                              std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                              VerifiedHandler onVerified);
    };
}

#pragma once

#include <drogon/drogon.h>

namespace api::v1::filters {
    // Lets through only tokens issued to the storefront. Must follow JwtGoogleFilter, which identifies the caller.
    class StorefrontFilter final : public drogon::HttpFilter<StorefrontFilter> {
    public:
        StorefrontFilter() = default;

        void doFilter(const drogon::HttpRequestPtr &request,
                      drogon::FilterCallback &&fcb,
                      drogon::FilterChainCallback &&fccb) override;
    };
}

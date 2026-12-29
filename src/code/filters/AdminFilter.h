#pragma once

#include <drogon/drogon.h>

namespace api::v1::filters {
    // Lets through only administrators signed in to the admin application. Must follow JwtGoogleFilter, which identifies the caller.
    class AdminFilter final : public drogon::HttpFilter<AdminFilter> {
    public:
        AdminFilter() = default;

        void doFilter(const drogon::HttpRequestPtr &request,
                      drogon::FilterCallback &&fcb,
                      drogon::FilterChainCallback &&fccb) override;
    };
}

#pragma once

#include <drogon/drogon.h>

namespace api::v1::filters {
    // Puts the caller's user id into the "user_id" attribute. Must follow JwtGoogleFilter, which identifies the caller.
    class CurrentUserFilter final : public drogon::HttpFilter<CurrentUserFilter> {
    public:
        CurrentUserFilter() = default;

        void doFilter(const drogon::HttpRequestPtr &request,
                      drogon::FilterCallback &&fcb,
                      drogon::FilterChainCallback &&fccb) override;
    };
}

#pragma once

#include <drogon/drogon.h>
#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string_view>

namespace api::v1 {
    // A write that the database refuses by raising an exception, and what the client is told then.
    struct Refusal {
        std::string_view raised;
        drogon::HttpStatusCode code;
        const char *message;
    };

    inline constexpr std::array refusals{
        Refusal{"owner_protected", drogon::k409Conflict, "The owner's account cannot be deleted"},
        Refusal{"owner_only", drogon::k403Forbidden, "Only an owner can grant or revoke the owner role"},
        Refusal{"last_owner", drogon::k409Conflict, "The last owner keeps the owner role"},
        // Raised by the trigger on orders.
        Refusal{"invalid_transition", drogon::k409Conflict, "The order cannot move to this status from the one it has"},
        Refusal{"tracking_required",
                drogon::k400BadRequest,
                "tracking_carrier and tracking_number are required to ship"}};

    // The refusal named in a database error, or nullptr.
    [[nodiscard]] inline const Refusal *findRefusal(const std::string_view error) {
        const auto *const found = std::ranges::find_if(refusals, [error](const Refusal &refusal) {
            return error.contains(refusal.raised);
        });
        return found == refusals.end() ? nullptr : found;
    }

    inline void
    respondRefusal(const Refusal &refusal,
                   const std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> &callbackPtr) {
        Json::Value error;
        error["error"] = refusal.message;
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(refusal.code);
        (*callbackPtr)(resp);
    }
}

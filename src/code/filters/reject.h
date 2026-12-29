#pragma once

#include "cors.h"

#include <drogon/drogon.h>

namespace api::v1::filters {
    inline void reject(const drogon::HttpRequestPtr &request,
                       const drogon::FilterCallback &callback,
                       const drogon::HttpStatusCode code,
                       const std::string &message) {
        Json::Value json;
        json["error"] = message;
        const auto res = drogon::HttpResponse::newHttpJsonResponse(std::move(json));
        res->setStatusCode(code);
        cors::attachCorsHeaders(request, res);
        callback(res);
    }
}  // namespace api::v1::filters

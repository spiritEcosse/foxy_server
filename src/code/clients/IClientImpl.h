#pragma once

#include "utils/BaseClass.h"

#include <string>
#include <string_view>
#include <cpr/cpr.h>
#include <json/value.h>

namespace api::v1 {
    class IClientImpl : public BaseClass {
    public:
        using BaseClass::BaseClass;

        [[nodiscard]] static std::string urlEncode(const std::string_view value);
        static bool parseJson(const cpr::Response& response, Json::Value& jsonResponse);
    };
}

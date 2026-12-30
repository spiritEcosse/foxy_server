#include "clients/IClientImpl.h"
#include "sentry_catcher/sentryHelper.h"

#include <fmt/format.h>
#include <json/reader.h>

namespace api::v1 {
    bool IClientImpl::parseJson(const cpr::Response& response, Json::Value& jsonResponse) {
        if(Json::Reader reader; !reader.parse(response.text, jsonResponse)) {
            sentryHelper(std::runtime_error(fmt::format("JSON parsing error: {}. Url: {}, Status: {}, Response: {}.",
                                                        reader.getFormattedErrorMessages(),
                                                        response.url.str(),
                                                        response.status_code,
                                                        response.text)),
                         "IClientImpl::parseJson");
            return false;
        }
        return true;
    }

    std::string IClientImpl::urlEncode(const std::string_view value) {
        std::string escaped;
        escaped.reserve(value.size());
        for(const char c: value) {
            if(isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                escaped += c;
            } else {
                escaped += fmt::format("%{:02X}", static_cast<unsigned int>(static_cast<unsigned char>(c)));
            }
        }
        return escaped;
    }
}

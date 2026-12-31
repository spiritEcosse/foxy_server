#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include "utils/config.h"

// A test build (CMake option FOXY_TEST_AUTH) can ask a fake on this machine about tokens instead of Google, so client
// end-to-end tests sign in without a Google account. Such a build trusts whatever that fake says: never deploy it.
namespace api::utils::test_auth {
    // A decimal number from 1 to 65535 and nothing else.
    [[nodiscard]] inline std::optional<uint16_t> parsePort(const std::string_view text) {
        uint16_t port = 0;
        const auto *const end = text.data() + text.size();
        const auto [last, error] = std::from_chars(text.data(), end, port);
        if(error != std::errc{} || last != end || port == 0)
            return std::nullopt;
        return port;
    }

    // "http://<loopback>:<port>" with nothing after the port, so no other host can be spelled into it.
    [[nodiscard]] inline bool isLoopbackHttpUrl(const std::string_view url) {
        constexpr std::array<std::string_view, 3> prefixes{"http://127.0.0.1:", "http://localhost:", "http://[::1]:"};
        return std::ranges::any_of(prefixes, [url](const std::string_view prefix) {
            return url.starts_with(prefix) && parsePort(url.substr(prefix.size())).has_value();
        });
    }

    // Where to ask about a token: Google, unless this is a test build and FOXY_TEST_TOKENINFO_HOST names a fake.
    [[nodiscard]] inline std::string tokenInfoHost(const std::string &googleHost) {
#ifdef FOXY_TEST_AUTH
        if(const auto fake = v1::getEnv("FOXY_TEST_TOKENINFO_HOST", ""); !fake.empty()) {
            if(!isLoopbackHttpUrl(fake))
                throw v1::ConfigError("FOXY_TEST_TOKENINFO_HOST must be http://<loopback>:<port>, got: " + fake);
            return fake;
        }
#endif
        return googleHost;
    }

#ifdef FOXY_TEST_AUTH
    // The port of a test build; not 8080 by default, where a development server may be listening.
    [[nodiscard]] inline uint16_t port() {
        const auto text = v1::getEnv("FOXY_TEST_PORT", "8090");
        const auto port = parsePort(text);
        if(!port)
            throw v1::ConfigError("FOXY_TEST_PORT is not a port number: " + text);
        return *port;
    }
#endif
}  // namespace api::utils::test_auth

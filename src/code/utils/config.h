#pragma once
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace api::v1 {

    struct ConfigError : public std::runtime_error {
        using std::runtime_error::runtime_error;
    };

    inline std::string getEnv(const char *name, const char *defaultValue = nullptr) {
        if(const char *val = std::getenv(name); val)
            return val;
        if(defaultValue)
            return defaultValue;
        throw ConfigError(std::string("Required environment variable not set: ") + name);
    }

    // Empty leaves the socket to libpq: /var/run/postgresql on Debian, /tmp with Homebrew. PGHOST is read here because
    // Drogon always writes host='...' into its connection string, and libpq then does not look at the variable.
    inline std::string getPgHost() {
        return getEnv("PGHOST", "");
    }

}  // namespace api::v1

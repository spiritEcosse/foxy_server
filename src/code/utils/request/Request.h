#pragma once

#include <charconv>
#include <string>
#include <string_view>

inline int getInt(const std::string &input, int defaultValue) {
    if(input.empty()) {
        return defaultValue;
    }
    try {
        return std::stoi(input);
    } catch(const std::invalid_argument &e) {
        LOG_ERROR << e.what() << "; input:" << input;
        return defaultValue;
    }
}

// A record id written as plain digits; 0 when the input is anything else.
inline int parseId(std::string_view input) {
    int id = 0;
    const auto *const end = input.data() + input.size();
    const auto [last, error] = std::from_chars(input.data(), end, id);
    return error == std::errc{} && last == end && id > 0 ? id : 0;
}

inline bool canBeInt(const std::string &input) {
    if(input.empty()) {
        return false;
    }
    try {
        std::stoi(input);
        return true;
    } catch(const std::invalid_argument &) {
        return false;
    }
}

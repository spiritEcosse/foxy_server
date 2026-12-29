#pragma once

#include <algorithm>
#include <charconv>
#include <string_view>

inline constexpr int maxPageSize = 100;

// A positive int written as plain digits; 0 when the input is anything else or does not fit.
inline int parseId(std::string_view input) {
    int id = 0;
    const auto *const end = input.data() + input.size();
    const auto [last, error] = std::from_chars(input.data(), end, id);
    return error == std::errc{} && last == end && id > 0 ? id : 0;
}

inline int parsePage(std::string_view input) {
    return std::max(parseId(input), 1);
}

inline int parseLimit(std::string_view input, int defaultLimit) {
    const int limit = parseId(input);
    return limit ? std::min(limit, maxPageSize) : defaultLimit;
}

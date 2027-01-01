#pragma once

#include <string>
#include <string_view>

inline std::string addExtraQuotes(const std::string& str) {
    std::string result;
    for(char c: str) {
        if(c == '\'') {
            result += "''";
        } else {
            result += c;
        }
    }
    return result;
}

// A LIKE pattern, ready to stand between quotes, that matches any text holding the input as it is written.
inline std::string likeContains(const std::string_view input) {
    std::string pattern = "%";
    for(const char c: input) {
        if(c == '%' || c == '_' || c == '\\') {
            pattern += '\\';
        }
        pattern += c;
    }
    pattern += '%';
    return addExtraQuotes(pattern);
}

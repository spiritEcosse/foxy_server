#pragma once

#include <string>
#include "utils/BaseClass.h"
#include <fmt/format.h>

namespace api::v1 {
    class BaseField final : public BaseClass {
    public:
        using BaseClass::BaseClass;

        explicit BaseField(std::string fieldName, const std::string_view& tableName) :
            fieldName(std::move(fieldName)), tableName(tableName) {}

        [[nodiscard]] std::string getFieldName() const {
            return fieldName;
        }

        [[nodiscard]] std::string getFullFieldName() const {
            return fmt::format(R"("{}"."{}")", tableName, fieldName);
        }

        [[nodiscard]] bool empty() const {
            return fieldName.empty();
        }

        [[nodiscard]] std::string getTableName() const {
            return tableName;
        }

    private:
        std::string fieldName;
        std::string tableName;
    };
}

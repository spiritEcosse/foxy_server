#pragma once

#include "models/BaseModel.h"
#include <charconv>

namespace api::v1 {
    class FinancialDetailsModel final : public BaseModel<FinancialDetailsModel> {
    public:
        using BaseModel::BaseModel;

        static const inline std::string tableName = "financial_details";

        struct Field : BaseModel::Field {
            static inline const auto taxRate = BaseField("tax_rate", tableName);
            static inline const auto gateway = BaseField("gateway", tableName);
            static inline const auto gatewayMerchantId = BaseField("gateway_merchant_id", tableName);
            static inline const auto merchantId = BaseField("merchant_id", tableName);
            static inline const auto merchantName = BaseField("merchant_name", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&taxRate, &gateway, &gatewayMerchantId, &merchantId, &merchantName};
                registerFields(fields);
            }
        };

        explicit FinancialDetailsModel(const Json::Value &json) : BaseModel(json) {
            taxRate = json[Field::taxRate.getFieldName()].asString();
            gateway = json[Field::gateway.getFieldName()].asString();
            gatewayMerchantId = json[Field::gatewayMerchantId.getFieldName()].asString();
            merchantId = json[Field::merchantId.getFieldName()].asString();
            merchantName = json[Field::merchantName.getFieldName()].asString();

            validateField(Field::taxRate.getFieldName(), taxRate, missingFields);
            validateField(Field::gateway.getFieldName(), gateway, missingFields);
            validateField(Field::gatewayMerchantId.getFieldName(), gatewayMerchantId, missingFields);
            validateField(Field::merchantId.getFieldName(), merchantId, missingFields);
            validateField(Field::merchantName.getFieldName(), merchantName, missingFields);
            validateTaxRate();
        }

        std::string taxRate;
        std::string gateway;
        std::string gatewayMerchantId;
        std::string merchantId;
        std::string merchantName;
        [[nodiscard]] SetMapFieldTypes getObjectValues() const;

    private:
        // The highest standard VAT rate in the EU is 27%.
        static constexpr double maxTaxRate = 0.3;

        // Order amounts are multiplied by the rate, so it is a fraction. The cap refuses a percentage such as 15,
        // and a 1 meant as 1%.
        void validateTaxRate() {
            if(taxRate.empty())
                return;  // already reported as required
            double rate = 0;
            const char *const end = taxRate.data() + taxRate.size();
            const auto [last, error] = std::from_chars(taxRate.data(), end, rate);
            // Negated as a whole so that "nan" is refused too.
            if(error != std::errc{} || last != end || !(rate >= 0 && rate <= maxTaxRate))
                missingFields[Field::taxRate.getFieldName()] = "tax_rate must be a number from 0 to 0.3";
        }
    };
}

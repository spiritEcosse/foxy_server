#pragma once

#include <optional>
#include <string>
#include <drogon/drogon.h>
#include "models/BaseModel.h"
#include "models/BasketModel.h"

// The fulfillment stages. "Returned" and "Cancelled" only remain on orders that already have them.
struct OrderStatus {
    static inline std::string confirmed = "Confirmed";
    static inline std::string crating = "Crating";
    static inline std::string transit = "Transit";
    static inline std::string delivered = "Delivered";
    static inline std::string refunded = "Refunded";
    static inline std::string returned = "Returned";
    static inline std::string cancelled = "Cancelled";
};

namespace api::v1 {
    class OrderModel final : public BaseModel<OrderModel> {
    public:
        using BaseModel::BaseModel;

        static const inline std::string tableName = "order";

        struct Field : BaseModel::Field {
            static inline const auto status = BaseField("status", tableName);
            static inline const auto basketId = BaseField("basket_id", tableName);
            static inline const auto total = BaseField("total", tableName);
            static inline const auto totalExTaxes = BaseField("total_ex_taxes", tableName);
            static inline const auto taxRate = BaseField("tax_rate", tableName);
            static inline const auto taxes = BaseField("taxes", tableName);
            static inline const auto userId = BaseField("user_id", tableName);
            static inline const auto reference = BaseField("reference", tableName);
            static inline const auto addressId = BaseField("address_id", tableName);
            static inline const auto returned = BaseField("returned", tableName);
            static inline const auto trackingCarrier = BaseField("tracking_carrier", tableName);
            static inline const auto trackingNumber = BaseField("tracking_number", tableName);
            static inline const auto refundedAt = BaseField("refunded_at", tableName);
            static inline const auto refundReference = BaseField("refund_reference", tableName);
            static inline const auto note = BaseField("note", tableName);
            static inline const auto number = BaseField("number", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&status,
                                            &basketId,
                                            &total,
                                            &totalExTaxes,
                                            &taxRate,
                                            &taxes,
                                            &userId,
                                            &reference,
                                            &addressId,
                                            &returned,
                                            &trackingCarrier,
                                            &trackingNumber,
                                            &refundedAt,
                                            &refundReference,
                                            &note,
                                            &number};
                registerFields(fields);
            }
        };

        std::string status = OrderStatus::confirmed;
        int basketId{};
        std::string total;
        std::string totalExTaxes;
        std::string taxRate;
        std::string taxes;
        bool returned = false;
        int userId{};
        int addressId{};
        std::string reference;
        std::string trackingCarrier;
        std::string trackingNumber;
        std::string refundReference;
        // Shown to the buyer.
        std::string note;

        explicit OrderModel(const Json::Value &json) : BaseModel(json) {
            basketId = json[Field::basketId.getFieldName()].asInt();
            total = json[Field::total.getFieldName()].asString();
            totalExTaxes = json[Field::totalExTaxes.getFieldName()].asString();
            taxRate = json[Field::taxRate.getFieldName()].asString();
            taxes = json[Field::taxes.getFieldName()].asString();
            userId = json[Field::userId.getFieldName()].asInt();
            addressId = json[Field::addressId.getFieldName()].asInt();
            returned = json[Field::returned.getFieldName()].asBool();
            readChoice(json,
                       Field::status,
                       {OrderStatus::confirmed,
                        OrderStatus::crating,
                        OrderStatus::transit,
                        OrderStatus::delivered,
                        OrderStatus::refunded,
                        OrderStatus::returned,
                        OrderStatus::cancelled},
                       status);
            readText(json, Field::trackingCarrier, trackingCarrier);
            readText(json, Field::trackingNumber, trackingNumber);
            readText(json, Field::refundReference, refundReference);
            readText(json, Field::note, note);

            validateField(Field::status.getFieldName(), status, missingFields);
            validateField(Field::basketId.getFieldName(), basketId, missingFields);
            validateField(Field::total.getFieldName(), total, missingFields);
            validateField(Field::totalExTaxes.getFieldName(), totalExTaxes, missingFields);
            validateField(Field::taxRate.getFieldName(), taxRate, missingFields);
            validateField(Field::taxes.getFieldName(), taxes, missingFields);
            validateField(Field::userId.getFieldName(), userId, missingFields);
            validateField(Field::addressId.getFieldName(), addressId, missingFields);
        }

        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        [[nodiscard]] static std::string
        sqlSelectList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);
        [[nodiscard]] std::string sqlSelectOne(const BaseField *field,
                                               std::string &&value,
                                               const std::map<std::string, std::string, std::less<>> &params) override;

        // The change of status that the body asks for, with the tracking, refund reference and note that come with
        // it. Nothing, with the reasons in errors, when the body cannot be used.
        [[nodiscard]] static std::optional<std::string>
        sqlUpdateStatus(int id, const Json::Value &json, Json::Value &errors);

        // Adds "status=to_fulfill" (what is waiting to be shipped) and "q" (number, or the buyer's name or email).
        static void applyFilters(QuerySet<OrderModel> &qs,
                                 QuerySet<OrderModel> &qsCount,
                                 const std::map<std::string, std::string, std::less<>> &params);

        [[nodiscard]] static JoinMap joinMap();
    };
}

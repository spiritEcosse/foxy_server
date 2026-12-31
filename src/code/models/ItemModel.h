#pragma once

#include <string>
#include "models/BaseModel.h"

namespace api::v1 {

    class ItemModel final : public BaseModel<ItemModel> {
    public:
        using BaseModel::BaseModel;
        static const inline std::string tableName = "item";

        struct Field : BaseModel::Field {
            static inline const auto title = BaseField("title", tableName);
            static inline const auto description = BaseField("description", tableName);
            static inline const auto metaDescription = BaseField("meta_description", tableName);
            static inline const auto shippingProfileId = BaseField("shipping_profile_id", tableName);
            static inline const auto slug = BaseField("slug", tableName);
            static inline const auto enabled = BaseField("enabled", tableName);
            static inline const auto price = BaseField("price", tableName);
            static inline const auto medium = BaseField("medium", tableName);
            static inline const auto dimensions = BaseField("dimensions", tableName);
            static inline const auto year = BaseField("year", tableName);
            static inline const auto sku = BaseField("sku", tableName);
            static inline const auto edition = BaseField("edition", tableName);
            static inline const auto orientation = BaseField("orientation", tableName);
            static inline const auto availability = BaseField("availability", tableName);
            static inline const auto artistNote = BaseField("artist_note", tableName);
            static inline const auto scriptureQuote = BaseField("scripture_quote", tableName);
            static inline const auto imageAlt = BaseField("image_alt", tableName);
            static inline const auto metaTitle = BaseField("meta_title", tableName);
            static inline const auto focusKeyword = BaseField("focus_keyword", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&title,
                                            &description,
                                            &metaDescription,
                                            &shippingProfileId,
                                            &slug,
                                            &price,
                                            &enabled,
                                            &medium,
                                            &dimensions,
                                            &year,
                                            &sku,
                                            &edition,
                                            &orientation,
                                            &availability,
                                            &artistNote,
                                            &scriptureQuote,
                                            &imageAlt,
                                            &metaTitle,
                                            &focusKeyword};
                registerFields(fields);
            }
        };

        std::string title;
        int shippingProfileId{};
        std::string description;
        std::string slug;
        bool enabled = true;
        std::string price;
        std::string metaDescription;
        std::string medium;
        std::string dimensions;
        int year{};
        std::string sku;
        std::string edition;
        std::string orientation = "portrait";
        std::string availability = "available";
        std::string artistNote;
        std::string scriptureQuote;
        std::string imageAlt;
        std::string metaTitle;
        std::string focusKeyword;

        explicit ItemModel(const Json::Value &json);

        [[nodiscard]] static QuerySet<ItemModel> qsCount();

        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        [[nodiscard]] static std::string
        sqlSelectList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);
        [[nodiscard]] std::string sqlSelectOne(const BaseField *field,
                                               std::string &&value,
                                               const std::map<std::string, std::string, std::less<>> &params) override;
        [[nodiscard]] static JoinMap joinMap();
        // The focus keyword is for the admin only, so these two leave it out.
        [[nodiscard]] static std::vector<const BaseField *> publicFields();
        [[nodiscard]] std::string fieldsJsonObject() override;
        [[nodiscard]] std::string writtenJsonObject() override;
        [[nodiscard]] static std::string
        sqlSelectAdminList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);
        // Up to four works that share a collection with this one; no row when the public cannot see it.
        [[nodiscard]] static std::string sqlSelectRelated(const BaseField *field, const std::string &value);
        // "'collections', ..." for the JSON object of one item.
        [[nodiscard]] static std::string collectionsJson(bool enabledOnly);

    private:
        // The rows of a public list: what a card of a work needs.
        [[nodiscard]] static QuerySet<ItemModel> qsCards(int limit);
        static void sortBy(QuerySet<ItemModel> &qs, std::string_view sort);
        // The conditions that the "q", "collection" and "ids" parameters put on a list.
        [[nodiscard]] static std::vector<std::string>
        listConditions(const std::map<std::string, std::string, std::less<>> &params, bool forAdmin);

        // The value of an optional field, or nullptr, noting the field as kept, when the body does not mention it.
        [[nodiscard]] const Json::Value *optionalValue(const Json::Value &json, const BaseField &field);
        void readText(const Json::Value &json, const BaseField &field, std::string &target);
        void readChoice(const Json::Value &json,
                        const BaseField &field,
                        std::initializer_list<std::string_view> choices,
                        std::string &target);
    };
}

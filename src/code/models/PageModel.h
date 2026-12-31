#pragma once

#include <string>
#include <chrono>
#include <drogon/drogon.h>
#include "models/BaseModel.h"

namespace api::v1 {
    class PageModel final : public BaseModel<PageModel> {
    public:
        using BaseModel::BaseModel;

        static const inline std::string tableName = "page";

        struct Field : BaseModel::Field {
            static inline const auto title = BaseField("title", tableName);
            static inline const auto description = BaseField("description", tableName);
            static inline const auto metaDescription = BaseField("meta_description", tableName);
            static inline const auto slug = BaseField("slug", tableName);
            static inline const auto canonicalUrl = BaseField("canonical_url", tableName);
            static inline const auto enabled = BaseField("enabled", tableName);
            static inline const auto layout = BaseField("template", tableName);
            static inline const auto eyebrow = BaseField("eyebrow", tableName);
            static inline const auto intro = BaseField("intro", tableName);
            static inline const auto sections = BaseField("sections", tableName);
            static inline const auto pullQuote = BaseField("pull_quote", tableName);
            static inline const auto inFooter = BaseField("in_footer", tableName);
            static inline const auto navLabel = BaseField("nav_label", tableName);
            static inline const auto metaTitle = BaseField("meta_title", tableName);
            static inline const auto focusKeyword = BaseField("focus_keyword", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&title,
                                            &description,
                                            &metaDescription,
                                            &slug,
                                            &canonicalUrl,
                                            &enabled,
                                            &layout,
                                            &eyebrow,
                                            &intro,
                                            &sections,
                                            &pullQuote,
                                            &inFooter,
                                            &navLabel,
                                            &metaTitle,
                                            &focusKeyword};
                registerFields(fields);
            }
        };

        std::string title;
        std::string slug;
        std::string description;
        std::string metaDescription;
        std::string canonicalUrl;
        bool enabled = false;
        // The column "template", a C++ keyword.
        std::string layout = "standard";
        std::string eyebrow;
        std::string intro;
        // A JSON array of {"heading", "body"} objects, in the order they are shown.
        std::string sections = "[]";
        std::string pullQuote;
        bool inFooter = false;
        std::string navLabel;
        std::string metaTitle;
        std::string focusKeyword;

        explicit PageModel(const Json::Value &json);

        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        // The focus keyword is for the admin only, so this leaves it out.
        [[nodiscard]] std::string fieldsJsonObject() override;
        [[nodiscard]] std::string writtenJsonObject() override;
        // Any page with everything, as an administrator sees it.
        [[nodiscard]] std::string sqlSelectOne(const BaseField *field,
                                               std::string &&value,
                                               const std::map<std::string, std::string, std::less<>> &params) override;
        // A page that is live.
        [[nodiscard]] std::string sqlSelectPublic(const BaseField *field, std::string &&value);
        // Live pages, by id, with what a link to them needs; "in_footer=true" leaves those the footer links to.
        [[nodiscard]] static std::string
        sqlSelectPublicList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);

    private:
        void readSections(const Json::Value &json);
        void readFlag(const Json::Value &json, const BaseField &field, bool &target);
    };
}

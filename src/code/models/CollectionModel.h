#pragma once

#include <string>
#include "models/BaseModel.h"
#include "utils/config.h"
#include <fmt/format.h>

namespace api::v1 {

    class CollectionModel final : public BaseModel<CollectionModel> {
    public:
        using BaseModel::BaseModel;
        static const inline std::string tableName = "collection";

        struct Field : BaseModel::Field {
            static inline const auto title = BaseField("title", tableName);
            static inline const auto slug = BaseField("slug", tableName);
            static inline const auto description = BaseField("description", tableName);
            static inline const auto metaDescription = BaseField("meta_description", tableName);
            static inline const auto enabled = BaseField("enabled", tableName);
            static inline const auto tagline = BaseField("tagline", tableName);
            static inline const auto themeHeading = BaseField("theme_heading", tableName);
            static inline const auto themeBody = BaseField("theme_body", tableName);
            static inline const auto scriptureQuote = BaseField("scripture_quote", tableName);
            static inline const auto image = BaseField("image", tableName);
            static inline const auto metaTitle = BaseField("meta_title", tableName);
            static inline const auto focusKeyword = BaseField("focus_keyword", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&title,
                                            &slug,
                                            &description,
                                            &metaDescription,
                                            &enabled,
                                            &tagline,
                                            &themeHeading,
                                            &themeBody,
                                            &scriptureQuote,
                                            &image,
                                            &metaTitle,
                                            &focusKeyword};
                registerFields(fields);
            }
        };

        std::string title;
        std::string slug;
        std::string description;
        std::string metaDescription;
        bool enabled = false;
        std::string tagline;
        std::string themeHeading;
        std::string themeBody;
        std::string scriptureQuote;
        // Stored as a path, like media.src, and read back as a URL.
        std::string image;
        std::string metaTitle;
        // For the admin only.
        std::string focusKeyword;

        explicit CollectionModel(const Json::Value &json) : BaseModel(json) {
            title = json[Field::title.getFieldName()].asString();
            slug = json[Field::slug.getFieldName()].asString();
            description = json[Field::description.getFieldName()].asString();
            metaDescription = json[Field::metaDescription.getFieldName()].asString();
            enabled = json[Field::enabled.getFieldName()].asBool();
            tagline = json[Field::tagline.getFieldName()].asString();
            themeHeading = json[Field::themeHeading.getFieldName()].asString();
            themeBody = json[Field::themeBody.getFieldName()].asString();
            scriptureQuote = json[Field::scriptureQuote.getFieldName()].asString();
            image = json[Field::image.getFieldName()].asString();
            // A client may send back the URL it has read.
            if(const auto prefix = fmt::format("https://{}/", getEnv("APP_CLOUD_NAME")); image.starts_with(prefix)) {
                image.erase(0, prefix.size());
            }

            readText(json, Field::metaTitle, metaTitle);
            readText(json, Field::focusKeyword, focusKeyword);

            validateField(Field::title.getFieldName(), title, missingFields);
            validateField(Field::slug.getFieldName(), slug, missingFields);
            validateField(Field::description.getFieldName(), description, missingFields);
        }

        [[nodiscard]] static QuerySet<CollectionModel> qsCount();

        [[nodiscard]] std::string fieldsJsonObject() override;
        [[nodiscard]] std::string writtenJsonObject() override;
        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        // A page of collections, newest first, to pass to buildQuery. The storefront sees only what is enabled.
        [[nodiscard]] static QuerySet<CollectionModel>
        qsData(const std::string &pageAlias, int limit, bool enabledOnly);
        [[nodiscard]] static std::string
        sqlSelectList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);
        // Any collection with all of its items, as an administrator sees it.
        [[nodiscard]] std::string sqlSelectOne(const BaseField *field,
                                               std::string &&value,
                                               const std::map<std::string, std::string, std::less<>> &params) override;
        // An enabled collection with its enabled items, found by slug.
        [[nodiscard]] std::string sqlSelectPublic(std::string &&slug);
        [[nodiscard]] static JoinMap joinMap();

    private:
        [[nodiscard]] static std::string imageUrl();
        // Read-only values computed from the collection's works. "cover" is the collection's own image, else the
        // picture of its first work; "src" is the picture of one work. An empty string means there is none.
        [[nodiscard]] static std::string coverUrl(bool enabledOnly);
        [[nodiscard]] static std::string itemsCount(bool enabledOnly);
        // A column of the work's main picture, or an empty string when it has none.
        [[nodiscard]] static std::string itemPicture(std::string_view column);
        [[nodiscard]] std::string sqlSelectWithItems(const BaseField *field, std::string &&value, bool enabledOnly);
    };
}

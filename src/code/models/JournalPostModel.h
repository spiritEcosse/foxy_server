#pragma once

#include <string>
#include <drogon/drogon.h>
#include "models/BaseModel.h"

namespace api::v1 {
    // A post of the studio's journal. It is about one work, whose image is the cover.
    class JournalPostModel final : public BaseModel<JournalPostModel> {
    public:
        using BaseModel::BaseModel;

        static const inline std::string tableName = "journal_post";

        struct Field : BaseModel::Field {
            static inline const auto title = BaseField("title", tableName);
            static inline const auto slug = BaseField("slug", tableName);
            static inline const auto tag = BaseField("tag", tableName);
            static inline const auto publishedOn = BaseField("published_on", tableName);
            static inline const auto excerpt = BaseField("excerpt", tableName);
            static inline const auto body = BaseField("body", tableName);
            static inline const auto itemId = BaseField("item_id", tableName);
            // Computed by the database from the body.
            static inline const auto readMinutes = BaseField("read_minutes", tableName);

            Field() : BaseModel::Field() {
                constexpr std::array fields{&title, &slug, &tag, &publishedOn, &excerpt, &body, &itemId, &readMinutes};
                registerFields(fields);
            }
        };

        std::string title;
        std::string slug;
        std::string tag;
        // YYYY-MM-DD; today for a new post that names none.
        std::string publishedOn;
        std::string excerpt;
        // A JSON array of paragraphs of plain text.
        std::string body = "[]";
        int itemId = 0;

        explicit JournalPostModel(const Json::Value &json);

        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        // Newest first, with what a card shows.
        [[nodiscard]] static std::string sqlSelectPublicList(int page, int limit);
        // A post as a reader sees it: with its work and up to three other posts.
        [[nodiscard]] std::string sqlSelectPublic(const BaseField *field, std::string &&value);

    private:
        void readBody(const Json::Value &json);
        void readDate(const Json::Value &json);
    };
}

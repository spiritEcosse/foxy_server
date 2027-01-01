#include "models/JournalPostModel.h"
#include "models/ItemModel.h"
#include "orm/QuerySet.h"
#include "utils/config.h"
#include "utils/db/StringUtils.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <fmt/chrono.h>
#include <fmt/format.h>

using namespace api::v1;

namespace {
    bool isNumber(const std::string_view text, int &number) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
        return error == std::errc() && end == text.data() + text.size();
    }

    // Whether the text is YYYY-MM-DD and names a day that exists.
    bool isDate(const std::string_view text) {
        int year = 0;
        int month = 0;
        int day = 0;
        if(text.size() != 10 || text[4] != '-' || text[7] != '-' || !isNumber(text.substr(0, 4), year) ||
           !isNumber(text.substr(5, 2), month) || !isNumber(text.substr(8, 2), day) || year < 1 || month < 1 ||
           day < 1) {
            return false;
        }
        return std::chrono::year_month_day{std::chrono::year{year},
                                           std::chrono::month{static_cast<unsigned>(month)},
                                           std::chrono::day{static_cast<unsigned>(day)}}
            .ok();
    }

    bool isParagraph(const Json::Value &paragraph) {
        return paragraph.isString() && !paragraph.asString().empty();
    }

    // The first image of the work a post is about; a hidden work shows nothing.
    std::string sqlCover(const std::string_view post) {
        return fmt::format(R"((SELECT format_src(media.src, '{}') FROM media JOIN item ON item.id = media.item_id )"
                           R"(WHERE item.id = {}.item_id AND item.enabled AND media.type = 'image' )"
                           R"(ORDER BY media.sort, media.id LIMIT 1))",
                           getEnv("APP_CLOUD_NAME"),
                           post);
    }

    std::string sqlCardObject(const std::string_view post) {
        return fmt::format("json_build_object('id', {0}.id, 'title', {0}.title, 'slug', {0}.slug, 'tag', {0}.tag, "
                           "'published_on', {0}.published_on, 'read_minutes', {0}.read_minutes, 'src', {1})",
                           post,
                           sqlCover(post));
    }
}  // namespace

JournalPostModel::JournalPostModel(const Json::Value &json) : BaseModel(json) {
    title = json[Field::title.getFieldName()].asString();
    slug = json[Field::slug.getFieldName()].asString();
    tag = json[Field::tag.getFieldName()].asString();
    excerpt = json[Field::excerpt.getFieldName()].asString();
    itemId = json[Field::itemId.getFieldName()].asInt();
    readDate(json);
    readBody(json);

    validateField(Field::title.getFieldName(), title, missingFields);
    validateField(Field::slug.getFieldName(), slug, missingFields);
    validateField(Field::tag.getFieldName(), tag, missingFields);
    validateField(Field::excerpt.getFieldName(), excerpt, missingFields);
    validateField(Field::itemId.getFieldName(), itemId, missingFields);
}

void JournalPostModel::readDate(const Json::Value &json) {
    readText(json, Field::publishedOn, publishedOn);
    if(publishedOn.empty()) {
        // A new post is dated today; an update keeps the date it has.
        keptFields.insert(&Field::publishedOn);
        publishedOn = fmt::format("{:%F}", std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()));
    } else if(!isDate(publishedOn)) {
        missingFields[Field::publishedOn.getFieldName()] = "published_on must be a date, YYYY-MM-DD";
    }
}

void JournalPostModel::readBody(const Json::Value &json) {
    const auto &value = json[Field::body.getFieldName()];
    if(!value.isArray() || value.empty() || !std::ranges::all_of(value, isParagraph)) {
        missingFields[Field::body.getFieldName()] = "body must be a list of paragraphs";
        return;
    }
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    writer["emitUTF8"] = true;
    body = Json::writeString(writer, value);
}

BaseModel<JournalPostModel>::SetMapFieldTypes JournalPostModel::getObjectValues() const {
    return {{&Field::title, title},
            {&Field::slug, slug},
            {&Field::tag, tag},
            {&Field::publishedOn, publishedOn},
            {&Field::excerpt, excerpt},
            {&Field::body, body},
            {&Field::itemId, itemId}};
}

std::string JournalPostModel::sqlSelectPublicList(const int page, int limit) {
    QuerySet<JournalPostModel> count("total", false, true);
    count.functions(Function("count(*)::integer"));
    auto qsPage = JournalPostModel::qsPage(page, limit);

    QuerySet<JournalPostModel> qs(limit, "data");
    qs.order_by(&Field::publishedOn, false)
        .order_by(&BaseModel::Field::id, false)
        .only(std::vector<const BaseField *>{&BaseModel::Field::id,
                                             &Field::title,
                                             &Field::slug,
                                             &Field::tag,
                                             &Field::publishedOn,
                                             &Field::excerpt,
                                             &Field::readMinutes})
        .functions(Function(fmt::format("{} AS src", sqlCover(tableName))))
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit));
    return BuildComplexQueries::buildQuery(std::move(count), std::move(qsPage), std::move(qs));
}

std::string JournalPostModel::sqlSelectPublic(const BaseField *field, std::string &&value) {
    const auto work = fmt::format(
        "(SELECT json_build_object('id', item.id, 'title', item.title, 'slug', item.slug, 'medium', item.medium, "
        "'dimensions', item.dimensions, 'price', item.price, 'availability', item.availability, 'src', {}) "
        "FROM item WHERE item.id = journal_post.item_id AND item.enabled)",
        sqlCover(tableName));
    const auto more =
        fmt::format("(SELECT COALESCE(json_agg({} ORDER BY other.published_on DESC, other.id DESC), '[]') FROM "
                    "(SELECT * FROM journal_post AS rest WHERE rest.id <> journal_post.id "
                    "ORDER BY rest.published_on DESC, rest.id DESC LIMIT 3) AS other)",
                    sqlCardObject("other"));

    QuerySet<JournalPostModel> qs(tableName, true, true);
    qs.filter(field, std::move(value))
        .jsonFields(addExtraQuotes(
            fmt::format("{}, 'src', {}, 'item', {}, 'more', {}", fieldsJsonObject(), sqlCover(tableName), work, more)));
    return qs.buildSelectOne();
}

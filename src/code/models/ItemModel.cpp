#include "models/ItemModel.h"
#include "models/MediaModel.h"
#include "models/ShippingRateModel.h"
#include "models/ShippingProfileModel.h"
#include "models/BasketItemModel.h"
#include "orm/QuerySet.h"
#include "utils/db/StringUtils.h"
#include "utils/config.h"
#include <fmt/format.h>
#include <chrono>
#include <sstream>

using namespace api::v1;

BaseModelImpl::JoinMap ItemModel::joinMap() {
    return {{MediaModel::tableName, {&BaseModel::Field::id, &MediaModel::Field::itemId}},
            {ShippingRateModel::tableName, {&Field::shippingProfileId, &ShippingRateModel::Field::shippingProfileId}},
            {ShippingProfileModel::tableName, {&Field::shippingProfileId, &BaseModel<ShippingProfileModel>::Field::id}},
            {BasketItemModel::tableName, {&BaseModel::Field::id, &BasketItemModel::Field::itemId}}};
}

ItemModel::ItemModel(const Json::Value &json) : BaseModel(json) {
    title = json[Field::title.getFieldName()].asString();
    slug = json[Field::slug.getFieldName()].asString();
    price = json[Field::price.getFieldName()].asString();

    readText(json, Field::description, description);
    readText(json, Field::metaDescription, metaDescription);
    readText(json, Field::medium, medium);
    readText(json, Field::dimensions, dimensions);
    readText(json, Field::sku, sku);
    readText(json, Field::edition, edition);
    readText(json, Field::artistNote, artistNote);
    readText(json, Field::scriptureQuote, scriptureQuote);
    readText(json, Field::metaTitle, metaTitle);
    readText(json, Field::focusKeyword, focusKeyword);
    readChoice(json, Field::orientation, {"portrait", "landscape", "square"}, orientation);
    readChoice(json, Field::availability, {"available", "reserved", "sold", "prints_only"}, availability);

    if(const auto *value = optionalValue(json, Field::enabled)) {
        enabled = value->asBool();
    }
    // Delivery estimates are counted from the profile, so it is required like the title.
    shippingProfileId = json[Field::shippingProfileId.getFieldName()].asInt();
    if(const auto *value = optionalValue(json, Field::year); value && !value->isNull()) {
        const auto today = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now());
        const int thisYear = static_cast<int>(std::chrono::year_month_day{today}.year());
        if(value->isInt() && value->asInt() >= 1 && value->asInt() <= thisYear) {
            year = value->asInt();
        } else {
            missingFields[Field::year.getFieldName()] =
                fmt::format("year must be a whole number from 1 to {}", thisYear);
        }
    }

    validateField(Field::title.getFieldName(), title, missingFields);
    validateField(Field::slug.getFieldName(), slug, missingFields);
    validateField(Field::shippingProfileId.getFieldName(), shippingProfileId, missingFields);
    validateField(Field::price.getFieldName(), price, missingFields);
}

const Json::Value *ItemModel::optionalValue(const Json::Value &json, const BaseField &field) {
    if(!json.isMember(field.getFieldName())) {
        keptFields.insert(&field);
        return nullptr;
    }
    return &json[field.getFieldName()];
}

void ItemModel::readText(const Json::Value &json, const BaseField &field, std::string &target) {
    if(const auto *value = optionalValue(json, field)) {
        target = value->asString();
    }
}

// null and "" mean that nothing was chosen: a new item gets the default, an update keeps what it has.
void ItemModel::readChoice(const Json::Value &json,
                           const BaseField &field,
                           const std::initializer_list<std::string_view> choices,
                           std::string &target) {
    const auto *value = optionalValue(json, field);
    if(!value || value->isNull() || (value->isString() && value->asString().empty())) {
        keptFields.insert(&field);
        return;
    }
    if(value->isString() && std::ranges::find(choices, value->asString()) != choices.end()) {
        target = value->asString();
        return;
    }
    missingFields[field.getFieldName()] =
        fmt::format("{} must be one of: {}", field.getFieldName(), fmt::join(choices.begin(), choices.end(), ", "));
}

std::vector<const BaseField *> ItemModel::publicFields() {
    auto fields = allSetFields();
    std::erase(fields, &Field::focusKeyword);
    return fields;
}

std::string ItemModel::fieldsJsonObject() {
    auto formattedFields = publicFields() | std::views::transform([](const BaseField *field) {
                               return fmt::format("'{}', {}", field->getFieldName(), field->getFullFieldName());
                           }) |
                           std::ranges::to<std::vector>();

    return fmt::to_string(fmt::join(formattedFields, ", "));
}

std::string ItemModel::writtenJsonObject() {
    return fmt::format("{}, '{}', {}",
                       fieldsJsonObject(),
                       Field::focusKeyword.getFieldName(),
                       Field::focusKeyword.getFullFieldName());
}

BaseModel<ItemModel>::SetMapFieldTypes ItemModel::getObjectValues() const {
    const auto numberOrNull = [](const int number) {
        return number ? ValueVariant{number} : ValueVariant{std::nullopt};
    };
    return {{&Field::title, title},
            {&Field::description, description},
            {&Field::metaDescription, metaDescription},
            {&Field::slug, slug},
            {&Field::shippingProfileId, shippingProfileId},
            {&Field::enabled, enabled},
            {&Field::price, price},
            {&Field::medium, medium},
            {&Field::dimensions, dimensions},
            {&Field::year, numberOrNull(year)},
            {&Field::sku, sku},
            {&Field::edition, edition},
            {&Field::orientation, orientation},
            {&Field::availability, availability},
            {&Field::artistNote, artistNote},
            {&Field::scriptureQuote, scriptureQuote},
            {&Field::metaTitle, metaTitle},
            {&Field::focusKeyword, focusKeyword}};
}

QuerySet<ItemModel> ItemModel::qsCount() {
    QuerySet<ItemModel> qsCount("total", false, true);
    return std::move(qsCount.filter(&Field::enabled, true).functions(Function("count(*)::integer")));
}

QuerySet<ItemModel> ItemModel::qsCards(const int limit) {
    QuerySet<MediaModel> qsMedia = MediaModel::qsMediaMinSort();
    std::string mediaAlias = qsMedia.getAlias();

    QuerySet<ItemModel> qs(limit, "data");
    qs.join<MediaModel>(std::move(qsMedia),
                        "image_media",
                        fmt::format(R"(AND {0}.type = 'image' AND {0}.row_num = 1)", "image_media"))
        .left_join<MediaModel>(std::move(mediaAlias),
                               "video_media",
                               fmt::format(R"(AND {0}.type = 'video' AND {0}.row_num = 1)", "video_media"))
        .filter(&Field::enabled, true)
        .only(publicFields())
        .functions(Function(fmt::format("format_src({}.src, '{}') as src", "image_media", getEnv("APP_CLOUD_NAME"))))
        .functions(Function(fmt::format("{}.alt as alt", "image_media")))
        .functions(
            Function(fmt::format("format_src({}.src, '{}') as src_video", "video_media", getEnv("APP_BUCKET_HOST"))));
    return qs;
}

void ItemModel::sortBy(QuerySet<ItemModel> &qs, const std::string_view sort) {
    if(sort == "new") {
        qs.order_by(Function(fmt::format("COALESCE({}, 0)", Field::year.getFullFieldName())), false);
    } else if(sort == "price_asc" || sort == "price_desc") {
        qs.order_by(&Field::price, sort == "price_asc");
    } else {
        // "featured", and whatever else was asked for.
        qs.order_by(&BaseModel::Field::updatedAt, false);
    }
    qs.order_by(&BaseModel::Field::id, false);
}

std::vector<std::string> ItemModel::listConditions(const std::map<std::string, std::string, std::less<>> &params,
                                                   const bool forAdmin) {
    // Enough for any search a person types, and a limit on what one request can make the database do.
    constexpr int maxWords = 20;
    const auto inCollection = [forAdmin](const std::string &condition) {
        return fmt::format("EXISTS (SELECT 1 FROM collection_item JOIN collection ON collection.id = "
                           "collection_item.collection_id WHERE collection_item.item_id = item.id AND {}{})",
                           condition,
                           forAdmin ? "" : " AND collection.enabled");
    };
    std::vector<std::string> conditions;

    if(const auto query = params.find("q"); query != params.end()) {
        std::istringstream words(query->second);
        std::string word;
        for(int count = 0; count < maxWords && words >> word; ++count) {
            const auto pattern = likeContains(word);
            const auto holds = [&pattern](const std::string_view column) {
                return fmt::format("{} ILIKE '{}'", column, pattern);
            };
            std::vector<std::string> places{holds("item.title"), holds("item.medium")};
            if(forAdmin) {
                places.push_back(holds("item.sku"));
            } else {
                places.insert(places.end(),
                              {holds("item.dimensions"),
                               holds("item.scripture_quote"),
                               holds("item.artist_note"),
                               holds("item.year::text"),
                               inCollection(holds("collection.title"))});
            }
            conditions.push_back(fmt::format("{}", fmt::join(places, " OR ")));
        }
    }

    if(const auto collection = params.find("collection"); collection != params.end() && !collection->second.empty()) {
        const int id = parseId(collection->second);
        conditions.push_back(
            inCollection(id ? fmt::format("collection.id = {}", id)
                            : fmt::format("collection.slug = '{}'", addExtraQuotes(collection->second))));
    }

    if(const auto ids = params.find("ids"); ids != params.end()) {
        // listLimit() has already refused anything but a list of ids.
        const auto values = parseIds(ids->second);
        conditions.push_back(values.empty() ? "false" : fmt::format("item.id IN ({})", fmt::join(values, ",")));
    }

    return conditions;
}

std::string
ItemModel::sqlSelectList(const int page, int limit, const std::map<std::string, std::string, std::less<>> &params) {
    auto count = ItemModel::qsCount();
    // A work without an image is not listed, so it is not counted either.
    count.filter(
        WhereClause::condition("EXISTS (SELECT 1 FROM media WHERE media.item_id = item.id AND media.type = 'image')"));
    auto qsPage = ItemModel::qsPage(page, limit);
    auto qs = qsCards(limit);
    for(const auto &condition: listConditions(params, false)) {
        count.filter(WhereClause::condition(condition));
        qs.filter(WhereClause::condition(condition));
    }
    const auto sort = params.find("sort");
    sortBy(qs, sort != params.end() ? sort->second : "");
    qs.offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit));
    return BuildComplexQueries::buildQuery(std::move(count), std::move(qsPage), std::move(qs));
}

std::string ItemModel::sqlSelectAdminList(const int page,
                                          int limit,
                                          const std::map<std::string, std::string, std::less<>> &params) {
    // The admin sees hidden items, so they are counted too.
    QuerySet<ItemModel> count("total", false, true);
    count.functions(Function("count(*)::integer"));
    auto qsPage = ItemModel::qsPage(page, limit);

    QuerySet<ItemModel> qs(limit, "data");
    qs.left_join<MediaModel>(MediaModel::qsMediaMinSort(),
                             "image_media",
                             fmt::format("AND {0}.type = 'image' AND {0}.row_num = 1", "image_media"))
        .order_by(&BaseModel::Field::updatedAt, false)
        .order_by(&BaseModel::Field::id, false)
        .only(allSetFields())
        .functions(Function(fmt::format("format_src(image_media.src, '{}') as src", getEnv("APP_CLOUD_NAME"))))
        .functions(Function("image_media.alt as alt"))
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit));
    for(const auto &condition: listConditions(params, true)) {
        count.filter(WhereClause::condition(condition));
        qs.filter(WhereClause::condition(condition));
    }
    return BuildComplexQueries::buildQuery(std::move(count), std::move(qsPage), std::move(qs));
}

std::string ItemModel::sqlSelectRelated(const BaseField *field, const std::string &value) {
    constexpr int related = 4;
    auto qs = qsCards(related);
    qs.filter(WhereClause::condition(
        "item.id <> (SELECT id FROM source) AND EXISTS (SELECT 1 FROM collection_item AS own "
        "JOIN collection_item AS other ON other.collection_id = own.collection_id "
        "JOIN collection ON collection.id = own.collection_id "
        "WHERE own.item_id = item.id AND other.item_id = (SELECT id FROM source) AND collection.enabled)"));
    sortBy(qs, "featured");

    return fmt::format("WITH source AS (SELECT item.id FROM item WHERE {} = '{}' AND item.enabled), data AS ({}) "
                       "SELECT json_build_object('data', COALESCE((SELECT json_agg(data.*) FROM data), '[]')) "
                       "FROM source",
                       field->getFullFieldName(),
                       addExtraQuotes(value),
                       qs.buildSelect());
}

std::string ItemModel::collectionsJson(const bool enabledOnly) {
    return fmt::format("'collections', COALESCE((SELECT json_agg(json_build_object('id', collection.id, 'title', "
                       "collection.title, 'slug', collection.slug) ORDER BY collection.id) FROM collection_item "
                       "JOIN collection ON collection.id = collection_item.collection_id "
                       "WHERE collection_item.item_id = item.id{}), '[]'::json)",
                       enabledOnly ? " AND collection.enabled" : "");
}

std::string ItemModel::sqlSelectOne(const BaseField *field,
                                    std::string &&value,
                                    [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
    QuerySet<MediaModel> qsMedia(0, MediaModel::tableName, false);
    qsMedia.filter(&MediaModel::Field::itemId, &BaseModel::Field::id)
        .functions(Function(
            fmt::format("json_agg(json_build_object({}) ORDER BY media.sort ASC)", MediaModel().fieldsJsonObject())));

    QuerySet<ItemModel> qsItem(tableName, true, true);
    qsItem.filter(field, std::move(value))
        .filter(&Field::enabled, true)
        .jsonFields(addExtraQuotes(fieldsJsonObject()))
        .functions(
            Function(addExtraQuotes(fmt::format(R"( 'media', COALESCE(({}), '[]'::json))", qsMedia.buildSelect()))),
            Function(addExtraQuotes(collectionsJson(true))));

    return qsItem.buildSelectOne();
}

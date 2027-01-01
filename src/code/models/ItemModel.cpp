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
    readText(json, Field::imageAlt, imageAlt);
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
            {&Field::imageAlt, imageAlt},
            {&Field::metaTitle, metaTitle},
            {&Field::focusKeyword, focusKeyword}};
}

QuerySet<ItemModel> ItemModel::qsCount() {
    QuerySet<ItemModel> qsCount("total", false, true);
    return std::move(qsCount.filter(&Field::enabled, true).functions(Function("count(*)::integer")));
}

std::string ItemModel::sqlSelectList(const int page,
                                     int limit,
                                     [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
    const auto &orderByItem = &BaseModel::Field::updatedAt;
    auto qsPage = ItemModel::qsPage(page, limit);

    std::string media_video = "media_video";
    const auto &itemID = &BaseModel::Field::id;
    auto mediaItemID = MediaModel::Field::itemId.getFullFieldName();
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
        .order_by(orderByItem, false)
        .order_by(itemID, false)
        .only(publicFields())
        .functions(Function(fmt::format("format_src({}.src, '{}') as src", "image_media", getEnv("APP_CLOUD_NAME"))))
        .functions(
            Function(fmt::format("format_src({}.src, '{}') as src_video", "video_media", getEnv("APP_BUCKET_HOST"))))
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit));
    return BuildComplexQueries::buildQuery(qsCount(), std::move(qsPage), std::move(qs));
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
            Function(addExtraQuotes(fmt::format(R"( 'media', COALESCE(({}), '[]'::json))", qsMedia.buildSelect()))));

    return qsItem.buildSelectOne();
}

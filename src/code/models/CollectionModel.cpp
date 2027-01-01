#include "models/CollectionModel.h"
#include "models/ItemModel.h"
#include "models/CollectionItemModel.h"
#include "orm/QuerySet.h"
#include "utils/db/StringUtils.h"
#include <fmt/format.h>

using namespace api::v1;

BaseModelImpl::JoinMap CollectionModel::joinMap() {
    return {{CollectionItemModel::tableName, {&BaseModel::Field::id, &CollectionItemModel::Field::collectionId}}};
}

BaseModel<CollectionModel>::SetMapFieldTypes CollectionModel::getObjectValues() const {
    return {{&Field::title, title},
            {&Field::slug, slug},
            {&Field::description, description},
            {&Field::metaDescription, metaDescription},
            {&Field::enabled, enabled},
            {&Field::tagline, tagline},
            {&Field::themeHeading, themeHeading},
            {&Field::themeBody, themeBody},
            {&Field::scriptureQuote, scriptureQuote},
            {&Field::image, image},
            {&Field::metaTitle, metaTitle},
            {&Field::focusKeyword, focusKeyword}};
}

QuerySet<CollectionModel> CollectionModel::qsCount() {
    QuerySet<CollectionModel> qsCount("total", false, true);
    return std::move(qsCount.filter(&Field::enabled, true).functions(Function("count(*)::integer")));
}

std::string CollectionModel::imageUrl() {
    return fmt::format("CASE WHEN {0} = '' THEN '' ELSE format_src({0}, '{1}') END",
                       Field::image.getFullFieldName(),
                       getEnv("APP_CLOUD_NAME"));
}

std::string CollectionModel::coverUrl(const bool enabledOnly) {
    return fmt::format("COALESCE(format_src(COALESCE(NULLIF({image}, ''), ("
                       "SELECT media.src FROM collection_item "
                       "JOIN item ON item.id = collection_item.item_id "
                       "JOIN media ON media.item_id = item.id AND media.type = 'image' "
                       "WHERE collection_item.collection_id = {id}{enabled} "
                       "ORDER BY item.id, media.sort, media.id LIMIT 1)), '{host}'), '')",
                       fmt::arg("image", Field::image.getFullFieldName()),
                       fmt::arg("id", BaseModel::Field::id.getFullFieldName()),
                       fmt::arg("enabled", enabledOnly ? " AND item.enabled" : ""),
                       fmt::arg("host", getEnv("APP_CLOUD_NAME")));
}

std::string CollectionModel::itemsCount(const bool enabledOnly) {
    return fmt::format("(SELECT count(*)::integer FROM collection_item "
                       "JOIN item ON item.id = collection_item.item_id "
                       "WHERE collection_item.collection_id = {}{})",
                       BaseModel::Field::id.getFullFieldName(),
                       enabledOnly ? " AND item.enabled" : "");
}

std::string CollectionModel::itemPicture(const std::string_view column) {
    return fmt::format("COALESCE((SELECT {} FROM media "
                       "WHERE media.item_id = item.id AND media.type = 'image' "
                       "ORDER BY media.sort, media.id LIMIT 1), '')",
                       column);
}

std::string CollectionModel::fieldsJsonObject() {
    auto formattedFields = allSetFieldsExcept(Field::focusKeyword) | std::views::transform([](const BaseField *field) {
                               return fmt::format("'{}', {}",
                                                  field->getFieldName(),
                                                  field == &Field::image ? imageUrl() : field->getFullFieldName());
                           }) |
                           std::ranges::to<std::vector>();

    return fmt::to_string(fmt::join(formattedFields, ", "));
}

std::string CollectionModel::writtenJsonObject() {
    return fmt::format("{}, '{}', {}",
                       fieldsJsonObject(),
                       Field::focusKeyword.getFieldName(),
                       Field::focusKeyword.getFullFieldName());
}

QuerySet<CollectionModel> CollectionModel::qsData(const std::string &pageAlias, int limit, const bool enabledOnly) {
    auto columns = allSetFieldsExcept(Field::image);
    if(enabledOnly) {
        std::erase(columns, &Field::focusKeyword);
    }

    QuerySet<CollectionModel> qs(limit, "data");
    qs.order_by(&BaseModel::Field::updatedAt, false)
        .order_by(&BaseModel::Field::id, false)
        .only(columns)
        .functions(Function(fmt::format("{} AS {}", imageUrl(), Field::image.getFieldName())),
                   Function(fmt::format("{} AS cover", coverUrl(enabledOnly))),
                   Function(fmt::format("{} AS items_count", itemsCount(enabledOnly))))
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", pageAlias, limit));
    if(enabledOnly) {
        qs.filter(&Field::enabled, true);
    }
    return qs;
}

std::string CollectionModel::sqlSelectList(const int page,
                                           int limit,
                                           const std::map<std::string, std::string, std::less<>> &params) {
    auto count = qsCount();
    auto qsPage = CollectionModel::qsPage(page, limit);
    auto qs = qsData(qsPage.alias(), limit, true);
    // The whole of "q", as typed, in the title or the tagline.
    if(const auto query = params.find("q"); query != params.end() && !query->second.empty()) {
        const auto condition = fmt::format("{0} ILIKE '{2}' OR {1} ILIKE '{2}'",
                                           Field::title.getFullFieldName(),
                                           Field::tagline.getFullFieldName(),
                                           likeContains(query->second));
        count.filter(WhereClause::condition(condition));
        qs.filter(WhereClause::condition(condition));
    }
    return BuildComplexQueries::buildQuery(std::move(count), std::move(qsPage), std::move(qs));
}

std::string
CollectionModel::sqlSelectOne(const BaseField *field,
                              std::string &&value,
                              [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
    return sqlSelectWithItems(field, std::move(value), false);
}

std::string CollectionModel::sqlSelectPublic(std::string &&slug) {
    return sqlSelectWithItems(&Field::slug, std::move(slug), true);
}

std::string CollectionModel::sqlSelectWithItems(const BaseField *field, std::string &&value, const bool enabledOnly) {
    QuerySet<ItemModel> qsItems(0, ItemModel::tableName, false);
    qsItems.join<CollectionItemModel>()
        .filter(&CollectionItemModel::Field::collectionId, &BaseModel::Field::id)
        .functions(
            Function(fmt::format("json_agg(json_build_object({}, 'src', {}, 'alt', {}) ORDER BY item.id ASC)",
                                 ItemModel().fieldsJsonObject(),
                                 itemPicture(fmt::format("format_src(media.src, '{}')", getEnv("APP_CLOUD_NAME"))),
                                 itemPicture("media.alt"))));

    QuerySet<CollectionModel> qsCollection(tableName, true, true);
    qsCollection.filter(field, std::move(value));
    if(enabledOnly) {
        qsItems.filter(&ItemModel::Field::enabled, true);
        qsCollection.filter(&Field::enabled, true);
    }
    qsCollection.jsonFields(addExtraQuotes(enabledOnly ? fieldsJsonObject() : writtenJsonObject()))
        .functions(
            Function(addExtraQuotes(fmt::format(R"( 'items', COALESCE(({}), '[]'::json))", qsItems.buildSelect()))),
            Function(addExtraQuotes(fmt::format("'cover', {}", coverUrl(enabledOnly)))),
            Function(addExtraQuotes(fmt::format("'items_count', {}", itemsCount(enabledOnly)))));

    return qsCollection.buildSelectOne();
}

#include "models/PageModel.h"
#include "orm/QuerySet.h"
#include "utils/db/StringUtils.h"
#include <fmt/format.h>

using namespace api::v1;

namespace {
    bool isSection(const Json::Value &section) {
        if(!section.isObject()) {
            return false;
        }
        for(const auto *const key: {"heading", "body"}) {
            if(section.isMember(key) && !section[key].isNull() && !section[key].isString()) {
                return false;
            }
        }
        return true;
    }
}  // namespace

PageModel::PageModel(const Json::Value &json) : BaseModel(json) {
    title = json[Field::title.getFieldName()].asString();
    slug = json[Field::slug.getFieldName()].asString();

    readText(json, Field::description, description);
    readText(json, Field::metaDescription, metaDescription);
    readText(json, Field::canonicalUrl, canonicalUrl);
    readText(json, Field::eyebrow, eyebrow);
    readText(json, Field::intro, intro);
    readText(json, Field::pullQuote, pullQuote);
    readText(json, Field::navLabel, navLabel);
    readText(json, Field::metaTitle, metaTitle);
    readText(json, Field::focusKeyword, focusKeyword);
    readChoice(json, Field::layout, {"standard", "policy", "about"}, layout);
    readFlag(json, Field::enabled, enabled);
    readFlag(json, Field::inFooter, inFooter);
    readSections(json);

    validateField(Field::title.getFieldName(), title, missingFields);
    validateField(Field::slug.getFieldName(), slug, missingFields);
}

void PageModel::readFlag(const Json::Value &json, const BaseField &field, bool &target) {
    if(const auto *value = optionalValue(json, field)) {
        target = value->asBool();
    }
}

// Stores only the heading and the body of each section; anything else in the request is dropped.
void PageModel::readSections(const Json::Value &json) {
    const auto *value = optionalValue(json, Field::sections);
    if(!value || value->isNull()) {
        return;
    }

    Json::Value stored(Json::arrayValue);
    bool valid = value->isArray();
    for(Json::ArrayIndex i = 0; valid && i < value->size(); ++i) {
        const auto &section = (*value)[i];
        if((valid = isSection(section))) {
            Json::Value entry;
            entry["heading"] = section.get("heading", "").asString();
            entry["body"] = section.get("body", "").asString();
            stored.append(std::move(entry));
        }
    }
    if(!valid) {
        missingFields[Field::sections.getFieldName()] = "sections must be a list of {heading, body} objects";
        return;
    }

    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    writer["emitUTF8"] = true;
    sections = Json::writeString(writer, stored);
}

BaseModel<PageModel>::SetMapFieldTypes PageModel::getObjectValues() const {
    // canonical_url is unique, so a page without one has none rather than an empty one.
    const auto url = canonicalUrl.empty() ? ValueVariant{std::nullopt} : ValueVariant{canonicalUrl};
    return {{&Field::title, title},
            {&Field::description, description},
            {&Field::metaDescription, metaDescription},
            {&Field::canonicalUrl, url},
            {&Field::slug, slug},
            {&Field::enabled, enabled},
            {&Field::layout, layout},
            {&Field::eyebrow, eyebrow},
            {&Field::intro, intro},
            {&Field::sections, sections},
            {&Field::pullQuote, pullQuote},
            {&Field::inFooter, inFooter},
            {&Field::navLabel, navLabel},
            {&Field::metaTitle, metaTitle},
            {&Field::focusKeyword, focusKeyword}};
}

std::string PageModel::fieldsJsonObject() {
    return jsonObjectOf(allSetFieldsExcept(Field::focusKeyword));
}

std::string PageModel::writtenJsonObject() {
    return fmt::format("{}, '{}', {}",
                       fieldsJsonObject(),
                       Field::focusKeyword.getFieldName(),
                       Field::focusKeyword.getFullFieldName());
}

std::string PageModel::sqlSelectOne(const BaseField *field,
                                    std::string &&value,
                                    [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
    QuerySet<PageModel> qs(tableName, true, true);
    qs.filter(field, std::move(value)).jsonFields(addExtraQuotes(writtenJsonObject()));
    return qs.buildSelectOne();
}

std::string PageModel::sqlSelectPublic(const BaseField *field, std::string &&value) {
    QuerySet<PageModel> qs(tableName, true, true);
    qs.filter(field, std::move(value)).filter(&Field::enabled, true).jsonFields(addExtraQuotes(fieldsJsonObject()));
    return qs.buildSelectOne();
}

std::string PageModel::sqlSelectPublicList(const int page,
                                           int limit,
                                           const std::map<std::string, std::string, std::less<>> &params) {
    QuerySet<PageModel> count("total", false, true);
    count.filter(&Field::enabled, true).functions(Function("count(*)::integer"));
    auto qsPage = PageModel::qsPage(page, limit);

    QuerySet<PageModel> qs(limit, "data");
    qs.filter(&Field::enabled, true)
        .order_by(&BaseModel::Field::id, true)
        .only(std::vector<const BaseField *>{&BaseModel::Field::id,
                                             &Field::title,
                                             &Field::slug,
                                             &Field::layout,
                                             &Field::inFooter,
                                             &Field::navLabel})
        .offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit));
    if(const auto footer = params.find("in_footer"); footer != params.end() && footer->second == "true") {
        count.filter(&Field::inFooter, true);
        qs.filter(&Field::inFooter, true);
    }
    return BuildComplexQueries::buildQuery(std::move(count), std::move(qsPage), std::move(qs));
}

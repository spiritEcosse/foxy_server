#pragma once

namespace api::v1 {

    template<class T>
    BaseModel<T>::BaseModel(const Json::Value &json) {
        if(json.isMember(Field::id.getFieldName())) {
            id = json[Field::id.getFieldName()].asInt();
        }
    }

    template<class T>
    std::string BaseModel<T>::sqlDelete(int id) {
        return fmt::format(R"(DELETE FROM "{}" WHERE {} = {})", T::tableName, T::Field::id.getFullFieldName(), id);
    }

    template<class T>
    std::string BaseModel<T>::sqlDeleteMultiple(const std::vector<int> &ids) {
        auto sql = fmt::format(R"(DELETE FROM "{}" WHERE {} IN ( )", T::tableName, T::Field::id.getFullFieldName());

        sql.append(ids | std::views::transform([](int id) {
                       return std::to_string(id);
                   }) |
                   std::views::join_with(',') | std::ranges::to<std::string>());
        sql.append(");");
        return sql;
    }

    template<class T>
    template<typename U>
    std::string BaseModel<T>::variantToSqlString(const U &arg) {
        using Type = std::decay_t<decltype(arg)>;
        if constexpr(std::is_same_v<Type, std::nullopt_t>) {
            return "Null";
        } else if constexpr(std::is_same_v<Type, std::chrono::system_clock::time_point>) {
            return timePointToString(arg);
        } else if constexpr(std::is_same_v<Type, std::string>) {
            return addExtraQuotes(arg);
        } else if constexpr(std::is_same_v<Type, int>) {
            return std::to_string(arg);
        } else if constexpr(std::is_same_v<Type, bool>) {
            return arg ? "true" : "false";
        } else if constexpr(std::is_same_v<Type, std::vector<std::string>>) {
            return "{" +
                   (arg | std::views::transform([](const auto &str) {
                        return addExtraQuotes(str);
                    }) |
                    std::views::join_with(',') | std::ranges::to<std::string>()) +
                   "}";
        } else {
            return std::string(arg);
        }
    }

    template<class T>
    std::string BaseModel<T>::sqlInsertSingle(const T &item) {
        std::string sql = " (";
        for(const auto &[key, value]: item.getObjectValues()) {
            std::visit(
                [&sql, this](const auto &arg) {
                    if(const std::string data = variantToSqlString(arg); data != "Null") {
                        sql.append("'").append(data).append("',");
                    } else {
                        sql.append(data).append(",");
                    }
                },
                value);
        }
        sql.pop_back();
        sql.append(")");
        return sql;
    }

    template<class T>
    void BaseModel<T>::sqlUpdateSingle(const T &item, TransparentMap &uniqueColumns) {
        for(const auto &[key, value]: item.getObjectValues()) {
            if(item.keptFields.contains(key))
                continue;
            std::visit(
                [&item, &uniqueColumns, &key, this](const auto &arg) {
                    if(const std::string data = variantToSqlString(arg); data != "Null") {
                        uniqueColumns[key->getFieldName()].append(
                            fmt::format(R"( WHEN {} = {} THEN '{}' )", T::Field::id.getFullFieldName(), item.id, data));
                    } else {
                        uniqueColumns[key->getFieldName()].append(
                            fmt::format(R"( WHEN {} = {} THEN {} )", T::Field::id.getFullFieldName(), item.id, data));
                    }
                },
                value);
        }
    }

    template<class T>
    std::string BaseModel<T>::sqlInsert(const T &item) {
        return fmt::format(R"(INSERT INTO "{}" ({}) VALUES {} RETURNING json_build_object({}))",
                           T::tableName,
                           fieldsToString(),
                           sqlInsertSingle(item),
                           writtenJsonObject());
    }

    template<class T>
    std::string BaseModel<T>::sqlInsertMultiple(const std::vector<T> &items) {
        std::string sql = fmt::format(R"(INSERT INTO "{}" ({}) VALUES )", T::tableName, fieldsToString());
        sql.append(items | std::views::transform([this](const auto &item) {
                       return sqlInsertSingle(item);
                   }) |
                   std::views::join_with(',') | std::ranges::to<std::string>());
        sql.append(" RETURNING json_build_object(" + writtenJsonObject() + ")");
        return sql;
    }

    template<class T>
    std::string BaseModel<T>::sqlUpdate(T &&item) {
        std::vector<T> items;
        items.push_back(std::move(item));
        return sqlUpdateMultiple(items);
    }

    template<class T>
    std::string BaseModel<T>::sqlUpdateMultiple(const std::vector<T> &items) {
        std::string sql = fmt::format(R"(UPDATE "{}" SET )", T::tableName);
        TransparentMap uniqueColumns;
        std::ranges::for_each(items, [this, &uniqueColumns](const auto &item) {
            sqlUpdateSingle(item, uniqueColumns);
        });
        auto ids = items | std::views::transform([](const auto &item) {
                       return std::to_string(item.id);
                   }) |
                   std::views::join_with(',') | std::ranges::to<std::string>();
        for(const auto &[key, value]: uniqueColumns) {
            sql.append(fmt::format("{} = CASE {} ELSE {} END,", key, value, key));
        }
        sql.pop_back();

        sql.append(fmt::format(" WHERE {} IN ({}){} ", T::Field::id.getFullFieldName(), ids, updateGuard()));
        sql.append(fmt::format(" RETURNING json_build_object({});", writtenJsonObject()));
        return sql;
    }

    template<class T>
    std::string BaseModel<T>::fieldsToString() {
        std::stringstream ss;
        for(const auto &[key, value]: T().getObjectValues()) {
            ss << key->getFieldName() << ", ";
        }
        return ss.str().substr(0, ss.str().size() - 2);
    }

    template<class T>
    std::vector<const BaseField *> BaseModel<T>::allSetFields() {
        const typename T::Field field;
        std::vector<const BaseField *> fields;
        fields.reserve(field.allFields.size());
        for(const auto &fieldNames = field.allFields; const auto &[fieldName, baseField]: fieldNames) {
            fields.emplace_back(baseField);
        }
        return fields;
    }

    template<class T>
    std::string
    BaseModel<T>::sqlSelectList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params) {
        auto qsCount = T::qsCount();
        auto qsPage = T::qsPage(page, limit);

        typename T::Field field;
        const auto orderIt = params.find("order");
        const auto orderValue = orderIt != params.end() ? orderIt->second : "";
        auto it = field.allFields.find(orderValue);
        const auto &orderField = (it != field.allFields.end()) ? field.allFields.at(orderValue) : &field.updatedAt;

        const auto directionIt = params.find("direction");
        bool isAsc = directionIt != params.end() && directionIt->second == "asc";

        QuerySet<T> qs(limit, "data");
        qs.offset(fmt::format("((SELECT * FROM {}) - 1) * {}", qsPage.alias(), limit))
            .only(allSetFields())
            .order_by(orderField, isAsc)
            .order_by(&T::Field::id, false);
        T::applyFilters(qs, qsCount, params);
        return BuildComplexQueries::buildQuery(std::move(qsCount), std::move(qsPage), std::move(qs));
    }

    template<class T>
    QuerySet<T> BaseModel<T>::qsCount() {
        QuerySet<T> qsCount("total", false, true);
        qsCount.functions(Function("count(*)::integer"));
        return qsCount;
    }

    template<class T>
    QuerySet<T> BaseModel<T>::qsPage(int page, int limit) {
        QuerySet<T> qs("_page", false, true);
        qs.functions(
            Function(fmt::format("GetValidPage({}, {}, (SELECT * FROM {}))", page, limit, T::qsCount().alias())));
        return qs;
    }

    template<class T>
    std::vector<const BaseField *> BaseModel<T>::allSetFieldsExcept(const BaseField &hidden) {
        auto fields = allSetFields();
        std::erase(fields, &hidden);
        return fields;
    }

    template<class T>
    const Json::Value *BaseModel<T>::optionalValue(const Json::Value &json, const BaseField &field) {
        if(!json.isMember(field.getFieldName())) {
            keptFields.insert(&field);
            return nullptr;
        }
        return &json[field.getFieldName()];
    }

    template<class T>
    void BaseModel<T>::readText(const Json::Value &json, const BaseField &field, std::string &target) {
        if(const auto *value = optionalValue(json, field)) {
            target = value->asString();
        }
    }

    template<class T>
    void BaseModel<T>::readFlag(const Json::Value &json, const BaseField &field, bool &target) {
        if(const auto *value = optionalValue(json, field)) {
            target = value->asBool();
        }
    }

    template<class T>
    void BaseModel<T>::readChoice(const Json::Value &json,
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

    template<class T>
    std::string BaseModel<T>::jsonObjectOf(const std::vector<const BaseField *> &fields) {
        auto formattedFields = fields | std::views::transform([](const BaseField *field) {
                                   return fmt::format("'{}', {}", field->getFieldName(), field->getFullFieldName());
                               }) |
                               std::ranges::to<std::vector>();

        return fmt::to_string(fmt::join(formattedFields, ", "));
    }

    template<class T>
    std::string BaseModel<T>::fieldsJsonObject() {
        std::string str;
        const typename T::Field field;
        for(const auto &fieldNames = field.allFields; const auto &[fieldName, baseField]: fieldNames) {
            str += fmt::format(R"('{}', {}, )", fieldName, baseField->getFullFieldName());
        }
        return str.substr(0, str.size() - 2);
    }

    template<class T>
    std::string BaseModel<T>::writtenJsonObject() {
        return fieldsJsonObject();
    }

    template<class T>
    std::string
    BaseModel<T>::sqlSelectOne(const BaseField *field,
                               std::string &&value,
                               [[maybe_unused]] const std::map<std::string, std::string, std::less<>> &params) {
        QuerySet<T> qs(T::tableName, true);
        qs.jsonFields(addExtraQuotes(fieldsJsonObject()));
        qs.filter(field, std::move(value));
        return qs.buildSelect();
    }

    template<class T>
    void BaseModel<T>::applyFilters(QuerySet<T> &qs,
                                    QuerySet<T> &qsCount,
                                    const std::map<std::string, std::string, std::less<>> &params) {
        typename T::Field field;
        for(const auto &[key, value]: params) {
            auto it = field.allFields.find(key);
            if(it != field.allFields.end()) {
                qs.filter(it->second, value);
                qsCount.filter(it->second, value);
            }
        }

        if(const auto ids = params.find("ids"); ids != params.end()) {
            const auto values = parseIds(ids->second);
            qs.filter(WhereClause::in(&BaseModel::Field::id, values));
            qsCount.filter(WhereClause::in(&BaseModel::Field::id, values));
        }
    }

}

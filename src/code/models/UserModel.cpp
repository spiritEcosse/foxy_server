#include "models/UserModel.h"
#include "models/OrderModel.h"
#include "utils/db/StringUtils.h"
#include <fmt/format.h>

using namespace api::v1;

BaseModelImpl::JoinMap UserModel::joinMap() {
    return {
        {OrderModel::tableName, {&BaseModel::Field::id, &OrderModel::Field::userId}},
    };
}

BaseModel<UserModel>::SetMapFieldTypes UserModel::getObjectValues() const {
    ValueVariant birthdayValue = birthday == "" ? ValueVariant{std::nullopt} : ValueVariant{birthday};
    return {{&Field::email, email},
            {&Field::firstName, firstName},
            {&Field::lastName, lastName},
            {&Field::birthday, birthdayValue},
            {&Field::hasNewsletter, hasNewsletter},
            {&Field::isAdmin, isAdmin},
            {&Field::role, role},
            {&Field::status, status},
            {&Field::notes, notes},
            {&Field::notifyOrders, notifyOrders},
            {&Field::notifyDrops, notifyDrops}};
}

std::string UserModel::updateGuard() const {
    // The setting lasts until the end of the statement's transaction.
    return keepOwnerRole ? " AND set_config('foxy.keep_owner_role', 'on', true) = 'on'" : "";
}

std::string UserModel::fieldsJsonObject() {
    return jsonObjectOf(allSetFieldsExcept(Field::notes));
}

std::string UserModel::writtenJsonObject() {
    return fmt::format("{}, '{}', {}",
                       fieldsJsonObject(),
                       Field::notes.getFieldName(),
                       Field::notes.getFullFieldName());
}

std::string UserModel::sqlDelete(const int id) {
    return fmt::format(R"(SELECT delete_account(id) FROM "{}" WHERE id = {})", tableName, id);
}

std::string UserModel::sqlDeleteMultiple(const std::vector<int> &ids) {
    const auto list = ids.empty() ? std::string("NULL") : fmt::format("{}", fmt::join(ids, ","));
    return fmt::format(R"(SELECT delete_account(id) FROM "{}" WHERE id IN ({}))", tableName, list);
}

void UserModel::applyFilters(QuerySet<UserModel> &qs,
                             QuerySet<UserModel> &qsCount,
                             const std::map<std::string, std::string, std::less<>> &params) {
    auto equalities = params;
    const auto role = equalities.find("role");
    const bool staff = role != equalities.end() && role->second == "staff";
    if(staff) {
        equalities.erase(role);
    }
    BaseModel::applyFilters(qs, qsCount, equalities);

    const auto narrow = [&qs, &qsCount](const std::string &condition) {
        qs.filter(WhereClause::condition(condition));
        qsCount.filter(WhereClause::condition(condition));
    };
    if(staff) {
        narrow(R"("user".role <> 'customer')");
    }
    if(const auto query = params.find("q"); query != params.end() && !query->second.empty()) {
        narrow(fmt::format(R"("user".email ILIKE '{0}' OR concat_ws(' ', "user".first_name, "user".last_name) )"
                           R"(ILIKE '{0}')",
                           likeContains(query->second)));
    }
}

std::string UserModel::sqlGetOrCreateUser() {
    return fmt::format(
        R"(INSERT INTO "{0}" ({1}) VALUES {2} ON CONFLICT (email) DO UPDATE SET email = EXCLUDED.email, )"
        R"(first_name = EXCLUDED.first_name, last_name = EXCLUDED.last_name, )"
        R"(status = CASE WHEN "{0}".status = 'invited' THEN 'active' ELSE "{0}".status END )"
        R"(RETURNING json_build_object({3}))",
        tableName,
        fieldsToString(),
        sqlInsertSingle(*this),
        fieldsJsonObject());
}

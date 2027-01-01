#include "controllers/User.h"
#include "orm/QuerySet.h"
#include <fmt/format.h>
#include <fmt/ranges.h>

using namespace api::v1;

void User::getOneAdmin(const drogon::HttpRequestPtr &,
                       std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                       std::string &&stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    if(!parseId(stringId))
        return respond(callbackPtr, drogon::k404NotFound);

    QuerySet<UserModel> qs(UserModel::tableName, true);
    qs.jsonFields(addExtraQuotes(UserModel().writtenJsonObject()))
        .filter(&BaseModel<UserModel>::Field::id, std::move(stringId));
    executeSqlQuery(callbackPtr, qs.buildSelect());
}

void User::updateOwnNotifications(const drogon::HttpRequestPtr &req,
                                  std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                  const std::string &stringId) const {
    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const int userId = currentUser(req, callbackPtr);
    if(!userId)
        return;
    const int id = parseId(stringId);
    if(!id)
        return respond(callbackPtr, drogon::k404NotFound);
    const auto json = body(req, callbackPtr);
    if(!json)
        return;

    std::vector<std::string> changes;
    bool valid = true;
    for(const auto *field:
        {&UserModel::Field::notifyOrders, &UserModel::Field::notifyDrops, &UserModel::Field::hasNewsletter}) {
        const auto name = field->getFieldName();
        if(!json->isMember(name))
            continue;
        const auto &value = (*json)[name];
        valid = valid && value.isBool();
        if(valid)
            changes.push_back(fmt::format("{} = {}", name, value.asBool()));
    }
    if(!valid || changes.empty())
        return respond(callbackPtr, drogon::k400BadRequest);

    auto query = fmt::format(R"(UPDATE "user" SET {} WHERE "user".id = {} RETURNING json_build_object({}))",
                             fmt::join(changes, ", "),
                             id,
                             UserModel().fieldsJsonObject());
    whenOwned(callbackPtr, userId, {{ownership.ownedIds, id}}, [this, callbackPtr, query = std::move(query)] {
        executeSqlQuery(callbackPtr, query);
    });
}

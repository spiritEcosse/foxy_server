#include "auth/Auth.h"
#include <drogon/drogon.h>
#include "models/UserModel.h"
#include <utils/jwt/JWT.h>
#include <optional>
#include <string>
#include "filters/JwtGoogleFilter.h"

using namespace api::v1;
using namespace drogon::orm;
using namespace api::utils::jwt;

namespace {
    // The "credentials" string of a login body, or nothing after answering 400.
    std::optional<std::string>
    readCredentials(const drogon::HttpRequestPtr &request,
                    const std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> &callbackPtr) {
        if(const auto &json = request->getJsonObject(); json && json->isObject() && (*json)["credentials"].isString())
            return (*json)["credentials"].asString();

        Json::Value error;
        error["error"] = "Invalid request body";
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
        return std::nullopt;
    }
}  // namespace

void Auth::googleLogin(const drogon::HttpRequestPtr &request,
                       std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto credentials = readCredentials(request, callbackPtr);
    if(!credentials) {
        return;
    }

    filters::JwtGoogleFilter::verifyTokenAndRespond(
        *credentials,
        callbackPtr,
        [this, callbackPtr](const Json::Value &tokenInfo) {
            if(!JWT::isStorefrontAudience(tokenInfo["aud"].asString())) {
                auto resp = drogon::HttpResponse::newHttpResponse();
                resp->setStatusCode(drogon::HttpStatusCode::k403Forbidden);
                return (*callbackPtr)(resp);
            }
            UserModel item(tokenInfo, true);
            if(!item.missingFields.empty()) {
                auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(item.missingFields));
                resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
                return (*callbackPtr)(resp);
            }

            executeSqlQuery(callbackPtr, item.sqlGetOrCreateUser(), [this](const Result &r, const auto &_callbackPtr) {
                const auto user = r[0][0].template as<Json::Value>();
                if(user["status"].asString() == "suspended") {
                    auto resp = drogon::HttpResponse::newHttpResponse();
                    resp->setStatusCode(drogon::HttpStatusCode::k403Forbidden);
                    return (*_callbackPtr)(resp);
                }
                handleSqlResult(r, _callbackPtr);
            });
        });
}

void Auth::googleLoginAdmin(const drogon::HttpRequestPtr &request,
                            std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    const auto credentials = readCredentials(request, callbackPtr);
    if(!credentials) {
        return;
    }

    filters::JwtGoogleFilter::verifyTokenAndRespond(
        *credentials,
        callbackPtr,
        [this, callbackPtr](const Json::Value &tokenInfo) {
            if(!JWT::isAdminAudience(tokenInfo["aud"].asString())) {
                auto resp = drogon::HttpResponse::newHttpResponse();
                resp->setStatusCode(drogon::HttpStatusCode::k403Forbidden);
                return (*callbackPtr)(resp);
            }
            UserModel item(tokenInfo, true);
            if(!item.missingFields.empty()) {
                auto resp = drogon::HttpResponse::newHttpResponse();
                resp->setStatusCode(drogon::HttpStatusCode::k401Unauthorized);
                return (*callbackPtr)(resp);
            }

            QuerySet<UserModel> qsUser("_user");
            qsUser.filter(&UserModel::Field::email, item.email)
                .jsonFields(UserModel().fieldsJsonObject())
                .filter(&UserModel::Field::isAdmin, true)
                .filter(&UserModel::Field::status, std::string("suspended"), Operator::NOT_EQUALS);
            executeSqlQuery(callbackPtr, qsUser.buildSelect());
        });
}

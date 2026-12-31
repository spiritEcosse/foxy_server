#pragma once

#include "utils/BaseClass.h"

#include <drogon/drogon.h>
#include "utils/request/Request.h"
#include <fmt/format.h>
#include "sentry_catcher/sentryHelper.h"

namespace api::v1 {
    template<class T, class R>
    class BaseCRUD : public BaseClass {
    protected:
        virtual void
        handleSqlResult(const drogon::orm::Result &r,
                        std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const;
        virtual void handleSqlResultCreating(
            const drogon::orm::Result &r,
            std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const;
        virtual void
        handleSqlResultItems(const drogon::orm::Result &r,
                             std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                             drogon::HttpStatusCode statusCode) const;
        virtual void handleSqlResultDeleting(
            const drogon::orm::Result &r,
            std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const;
        void executeSqlQuery(std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                             const std::string &query,
                             std::function<void(const drogon::orm::Result &,
                                                std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>>)>
                                 handler = nullptr) const;
        void handleSqlError(const drogon::orm::DrogonDbException &e,
                            std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const;
        [[nodiscard]] virtual drogon::HttpResponsePtr checkBody(const drogon::HttpRequestPtr &req) const;
        [[nodiscard]] bool
        checkItemsEmpty(const drogon::HttpRequestPtr &req,
                        std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const;
        [[nodiscard]] virtual drogon::HttpResponsePtr check404(const drogon::HttpRequestPtr &req, bool raise404) const;
        [[nodiscard]] static Json::Value getJsonResponse(const drogon::orm::Result &r);
        void getItem(const drogon::HttpRequestPtr &req,
                     std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                     std::function<void(T)> successCallback) const;
        void getItems(const drogon::HttpRequestPtr &req,
                      std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                      std::function<void(std::vector<T>)> successCallback) const;

    public:
        virtual void getOne(const drogon::HttpRequestPtr &req,
                            std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                            std::string &&stringId) const;
        virtual void createItem(const drogon::HttpRequestPtr &req,
                                std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        virtual void createItems(const drogon::HttpRequestPtr &req,
                                 std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        virtual void getList(const drogon::HttpRequestPtr &req,
                             std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        virtual void updateItem(const drogon::HttpRequestPtr &req,
                                std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                const std::string &) const;
        virtual void updateItems(const drogon::HttpRequestPtr &req,
                                 std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        virtual void deleteItem(const drogon::HttpRequestPtr &req,
                                std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                const std::string &) const;
        virtual void deleteItems(const drogon::HttpRequestPtr &req,
                                 std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        // Page size of a list request: every requested record when "ids" comes without a limit.
        // Answers 400 and returns nothing when "ids" is not a list of at most maxPageSize ids.
        std::optional<int> listLimit(const drogon::HttpRequestPtr &req,
                                     const std::function<void(const drogon::HttpResponsePtr &)> &callback) const;
        virtual std::map<std::string, std::string, std::less<>>
        convertSafeStringMapToStdMap(const drogon::SafeStringMap<std::string> &safeMap) const;
    };
}

template<class T, class R>
std::optional<int>
api::v1::BaseCRUD<T, R>::listLimit(const drogon::HttpRequestPtr &req,
                                   const std::function<void(const drogon::HttpResponsePtr &)> &callback) const {
    constexpr int defaultLimit = 25;
    const auto &limit = req->getParameter("limit");
    const auto &parameters = req->getParameters();
    const auto ids = parameters.find("ids");
    if(ids == parameters.end())
        return parseLimit(limit, defaultLimit);

    const auto count = static_cast<int>(parseIds(ids->second).size());
    if(!count || count > maxPageSize) {
        Json::Value error;
        error["error"] = fmt::format("ids must be 1 to {} comma-separated positive integers", maxPageSize);
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        callback(resp);
        return std::nullopt;
    }
    return parseLimit(limit, count);
}

template<class T, class R>
std::map<std::string, std::string, std::less<>>
api::v1::BaseCRUD<T, R>::convertSafeStringMapToStdMap(const drogon::SafeStringMap<std::string> &safeMap) const {
    std::map<std::string, std::string, std::less<>> params;
    for(const auto &[key, value]: safeMap) {
        if(key != "page" && key != "limit" && key != "sort") {
            params[key] = value;
        }
    }
    return params;
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::deleteItem(const drogon::HttpRequestPtr &req,
                                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                         const std::string &stringId) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    int id = parseId(stringId);
    if(auto resp = check404(req, !id)) {
        (*callbackPtr)(resp);
        return;
    }

    std::string query = T().sqlDelete(id);
    executeSqlQuery(callbackPtr,
                    query,
                    [this](const drogon::orm::Result &r,
                           std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
                        this->handleSqlResultDeleting(r, _callbackPtr);
                    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::deleteItems(const drogon::HttpRequestPtr &req,
                                          std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    if(checkItemsEmpty(req, callbackPtr)) {
        return;
    }
    Json::Value jsonObject = *req->getJsonObject();
    auto itemsJson = jsonObject["items"];

    std::vector<int> ids;
    std::ranges::for_each(itemsJson, [&ids](const auto &item) {
        ids.emplace_back(item.asInt());
    });

    std::string query = T().sqlDeleteMultiple(ids);
    executeSqlQuery(callbackPtr,
                    query,
                    [this](const drogon::orm::Result &r,
                           std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
                        this->handleSqlResultDeleting(r, _callbackPtr);
                    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::getItem(const drogon::HttpRequestPtr &req,
                                      std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
                                      std::function<void(T)> successCallback) const {
    if(auto resp = checkBody(req); resp) {
        (*callbackPtr)(resp);
        return;
    }

    Json::Value jsonObject = *req->getJsonObject();
    T item(std::move(jsonObject));
    if(!item.missingFields.empty()) {
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(item.missingFields));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
        return;
    }
    successCallback(std::move(item));
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::getItems(
    const drogon::HttpRequestPtr &req,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
    std::function<void(std::vector<T>)> successCallback) const {
    if(const auto resp = checkBody(req); resp) {
        (*callbackPtr)(resp);
        return;
    }

    Json::Value jsonObject = *req->getJsonObject();
    auto itemsJson = jsonObject["items"];
    if(itemsJson.empty()) {
        Json::Value jsonResponse;
        jsonResponse["error"] = "Empty items";
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(jsonResponse));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
        return;
    }

    std::vector<T> items;
    int index = 1;
    Json::Value jsonResponseError;

    std::ranges::for_each(itemsJson, [&items, &index, &jsonResponseError, &req](const auto &jsonItem) {
        if(jsonItem[T::Field::id.getFieldName()].asInt() == 0 && req->method() == drogon::Put) {
            jsonResponseError[std::to_string(index)] = "id is required";
        } else {
            if(T item(std::move(jsonItem)); !item.missingFields.empty()) {
                jsonResponseError[std::to_string(index)] = item.missingFields;
            } else {
                items.emplace_back(std::move(item));
            }
        }

        ++index;
    });

    if(!jsonResponseError.empty()) {
        const auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(jsonResponseError));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
        return;
    }

    successCallback(std::move(items));
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::createItem(const drogon::HttpRequestPtr &req,
                                         std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    getItem(req, callbackPtr, [this, callbackPtr](T item) {
        std::string query = T().sqlInsert(item);
        executeSqlQuery(callbackPtr,
                        query,
                        [this](const drogon::orm::Result &r,
                               std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
                            this->handleSqlResultCreating(r, _callbackPtr);
                        });
    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::createItems(const drogon::HttpRequestPtr &req,
                                          std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    getItems(req, callbackPtr, [this, callbackPtr](std::vector<T> items) {
        std::string query = T().sqlInsertMultiple(items);
        executeSqlQuery(callbackPtr,
                        query,
                        [this](const drogon::orm::Result &r,
                               std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
                            this->handleSqlResultItems(r, _callbackPtr, drogon::HttpStatusCode::k201Created);
                        });
    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::updateItems(const drogon::HttpRequestPtr &req,
                                          std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    getItems(req, callbackPtr, [this, callbackPtr](std::vector<T> items) {
        std::string query = T().sqlUpdateMultiple(items);
        executeSqlQuery(callbackPtr,
                        query,
                        [this](const drogon::orm::Result &r,
                               std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
                            this->handleSqlResultItems(r, _callbackPtr, drogon::HttpStatusCode::k200OK);
                        });
    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::getList(const drogon::HttpRequestPtr &req,
                                      std::function<void(const drogon::HttpResponsePtr &)> &&callback) const {
    const int page = parsePage(req->getParameter("page"));
    const auto limit = listLimit(req, callback);
    if(!limit)
        return;

    const auto callbackPtr =
        std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));
    executeSqlQuery(callbackPtr, T::sqlSelectList(page, *limit, convertSafeStringMapToStdMap(req->getParameters())));
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::getOne([[maybe_unused]] const drogon::HttpRequestPtr &req,
                                     std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                     std::string &&stringId) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    bool isInt = parseId(stringId) != 0;
    if(auto resp = check404(req, !isInt)) {
        (*callbackPtr)(resp);
        return;
    }

    const std::string query = T().sqlSelectOne(&T::Field::id, std::move(stringId), {});
    executeSqlQuery(callbackPtr, query);
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::updateItem(const drogon::HttpRequestPtr &req,
                                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                         const std::string &stringId) const {
    auto callbackPtr = std::make_shared<std::function<void(const drogon::HttpResponsePtr &)>>(std::move(callback));

    getItem(req, callbackPtr, [this, callbackPtr, stringId](T item) {
        int id = parseId(stringId);
        if(!id) {
            auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setStatusCode(drogon::HttpStatusCode::k404NotFound);
            (*callbackPtr)(resp);
            return;
        }
        item.id = id;
        std::string query = T().sqlUpdate(std::move(item));
        executeSqlQuery(callbackPtr, query);
    });
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::executeSqlQuery(
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
    const std::string &query,
    std::function<void(const drogon::orm::Result &,
                       std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>>)> handler) const {
    if(handler == nullptr) {
        handler = [this](const drogon::orm::Result &r,
                         std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> _callbackPtr) {
            this->handleSqlResult(r, _callbackPtr);
        };
    }
    const auto dbClient = drogon::app().getFastDbClient("default");
    *dbClient << query >> [callbackPtr, handler](const drogon::orm::Result &r) {
        if(r.affectedRows() == 0) {
            const auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setStatusCode(drogon::HttpStatusCode::k404NotFound);
            (*callbackPtr)(resp);
        } else {
            handler(r, callbackPtr);
        }
    } >> [this, callbackPtr](const drogon::orm::DrogonDbException &e) {
        this->handleSqlError(e, callbackPtr);
    };
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::handleSqlResult(
    const drogon::orm::Result &r,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const {
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(R::getJsonResponse(r)));
    if(r.empty()) {
        resp->setStatusCode(drogon::HttpStatusCode::k404NotFound);
    } else {
        resp->setStatusCode(drogon::HttpStatusCode::k200OK);
    }
    (*callbackPtr)(resp);
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::handleSqlResultCreating(
    const drogon::orm::Result &r,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const {
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(R::getJsonResponse(r)));
    resp->setStatusCode(drogon::HttpStatusCode::k201Created);
    (*callbackPtr)(resp);
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::handleSqlResultItems(
    const drogon::orm::Result &r,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr,
    drogon::HttpStatusCode statusCode) const {
    Json::Value jsonResponse;
    for(const auto &row: r) {
        Json::Value item;
        item = row[0].as<Json::Value>();
        jsonResponse["items"].append(item);
    }
    auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(jsonResponse));
    resp->setStatusCode(statusCode);
    (*callbackPtr)(resp);
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::handleSqlResultDeleting(
    const drogon::orm::Result &r,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const {
    auto resp = drogon::HttpResponse::newHttpResponse();
    resp->setStatusCode(drogon::HttpStatusCode::k204NoContent);
    resp->setContentTypeCode(drogon::ContentType::CT_APPLICATION_JSON);
    (*callbackPtr)(resp);
}

template<class T, class R>
void api::v1::BaseCRUD<T, R>::handleSqlError(
    const drogon::orm::DrogonDbException &e,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const {
    std::string errorMsg = e.base().what();
    if(errorMsg.contains("duplicate key value violates unique constraint")) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::HttpStatusCode::k409Conflict);
        (*callbackPtr)(resp);
    } else if(errorMsg.contains("not_found")) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::HttpStatusCode::k404NotFound);
        (*callbackPtr)(resp);
    } else if(errorMsg.contains("journal_post_item_id_fkey")) {
        Json::Value error;
        error["error"] = "item_id does not name an item";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
    } else if(errorMsg.contains("owner_protected")) {
        Json::Value error;
        error["error"] = "The owner's account cannot be deleted";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(drogon::HttpStatusCode::k409Conflict);
        (*callbackPtr)(resp);
    } else if(errorMsg.contains("invalid_transition") || errorMsg.contains("tracking_required")) {
        // Raised by the trigger on orders.
        const bool wrongStage = errorMsg.contains("invalid_transition");
        Json::Value error;
        error["error"] = wrongStage ? "The order cannot move to this status from the one it has"
                                    : "tracking_carrier and tracking_number are required to ship";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(error));
        resp->setStatusCode(wrongStage ? drogon::HttpStatusCode::k409Conflict : drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
    } else {
        std::string error = e.base().what();
        sentryHelper(error, "handleSqlError");
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::HttpStatusCode::k500InternalServerError);
        (*callbackPtr)(resp);
    }
}

template<class T, class R>
Json::Value api::v1::BaseCRUD<T, R>::getJsonResponse(const drogon::orm::Result &r) {
    return r[0][0].as<Json::Value>();
}

template<class T, class R>
bool api::v1::BaseCRUD<T, R>::checkItemsEmpty(
    const drogon::HttpRequestPtr &req,
    std::shared_ptr<std::function<void(const drogon::HttpResponsePtr &)>> callbackPtr) const {
    if(const Json::Value jsonObject = *req->getJsonObject(); jsonObject["items"].empty()) {
        Json::Value jsonResponse;
        jsonResponse["error"] = "Empty items";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(jsonResponse));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        (*callbackPtr)(resp);
        return true;
    }
    return false;
}

template<class T, class R>
drogon::HttpResponsePtr api::v1::BaseCRUD<T, R>::checkBody(const drogon::HttpRequestPtr &req) const {
    if(!req->bodyLength()) {
        Json::Value jsonResponse;
        jsonResponse["error"] = "Empty body";
        auto resp = drogon::HttpResponse::newHttpJsonResponse(std::move(jsonResponse));
        resp->setStatusCode(drogon::HttpStatusCode::k400BadRequest);
        return resp;
    }
    return nullptr;
}

template<class T, class R>
drogon::HttpResponsePtr api::v1::BaseCRUD<T, R>::check404(const drogon::HttpRequestPtr &req, bool raise404) const {
    if(raise404) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::HttpStatusCode::k404NotFound);
        return resp;
    }
    return nullptr;
}

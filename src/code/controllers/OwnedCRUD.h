#pragma once

#include "BaseCRUD.h"

#include <fmt/format.h>
#include <fmt/ranges.h>

namespace api::v1 {
    // Each selects the ids of one kind of record that belong to a user; "{}" stands for the user id.
    namespace owned {
        inline constexpr std::string_view self = "SELECT {}";
        inline constexpr std::string_view address = "SELECT id FROM address WHERE user_id = {}";
        inline constexpr std::string_view basket = "SELECT id FROM basket WHERE user_id = {}";
        inline constexpr std::string_view order = R"(SELECT id FROM "order" WHERE user_id = {})";
        inline constexpr std::string_view basketItem =
            "SELECT basket_item.id FROM basket_item JOIN basket ON basket.id = basket_item.basket_id "
            "WHERE basket.user_id = {}";
    }  // namespace owned

    struct OwnedReference {
        const char *field;
        std::string_view ownedIds;
    };

    // What a user may reach through the user routes of one controller.
    struct Ownership {
        std::string_view ownedIds;  // the controller's own records
        std::vector<OwnedReference> references{};  // fields of a body that point at records of the user
        const char *userField = nullptr;  // field of a body that names the owner
        const char *listParameter = nullptr;  // filter that limits a list to the user
    };

    // Handlers for user routes: BaseCRUD narrowed to the records of the calling user, as declared by R::ownership.
    // Every route using them needs CurrentUserFilter; without it they refuse the request.
    template<class T, class R>
    class OwnedCRUD : public BaseCRUD<T, R> {
        using Callback = std::function<void(const drogon::HttpResponsePtr &)>;
        using CallbackPtr = std::shared_ptr<Callback>;
        // Pairs of "ids the user owns" and an id the request wants to use.
        using Claims = std::vector<std::pair<std::string_view, int>>;

        static void respond(const CallbackPtr &callbackPtr, const drogon::HttpStatusCode code) {
            const auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setStatusCode(code);
            (*callbackPtr)(resp);
        }

        static Callback forward(const CallbackPtr &callbackPtr) {
            return [callbackPtr](const drogon::HttpResponsePtr &resp) {
                (*callbackPtr)(resp);
            };
        }

        static int currentUser(const drogon::HttpRequestPtr &req, const CallbackPtr &callbackPtr) {
            const int userId = req->attributes()->template get<int>("user_id");
            if(!userId)
                respond(callbackPtr, drogon::k403Forbidden);
            return userId;
        }

        // Runs next only when every claimed id belongs to the user, and answers 404 otherwise.
        void whenOwned(const CallbackPtr &callbackPtr,
                       const int userId,
                       const Claims &claims,
                       std::function<void()> next) const {
            if(claims.empty())
                return next();

            std::vector<std::string> conditions;
            for(const auto &[ownedIds, id]: claims) {
                conditions.push_back(fmt::format("{} IN ({})", id, fmt::format(fmt::runtime(ownedIds), userId)));
            }
            this->executeSqlQuery(callbackPtr,
                                  fmt::format("SELECT 1 WHERE {}", fmt::join(conditions, " AND ")),
                                  [next = std::move(next)](const drogon::orm::Result &, const CallbackPtr &) {
                                      next();
                                  });
        }

        // Makes the user the owner of a record from a body and notes what it points at.
        // False when the record cannot be checked.
        static bool claim(Json::Value &item, const int userId, Claims &claims) {
            if(!item.isObject())
                return false;
            for(const auto &[field, ownedIds]: R::ownership.references) {
                if(!item.isMember(field) || item[field].isNull())
                    continue;
                if(!item[field].isInt())
                    return false;
                if(const int id = item[field].asInt(); id)
                    claims.emplace_back(ownedIds, id);
            }
            if(R::ownership.userField)
                item[R::ownership.userField] = userId;
            return true;
        }

        // The body of a write request, or nullptr after answering 400.
        std::shared_ptr<Json::Value> body(const drogon::HttpRequestPtr &req, const CallbackPtr &callbackPtr) const {
            if(const auto resp = this->checkBody(req)) {
                (*callbackPtr)(resp);
                return nullptr;
            }
            auto json = req->getJsonObject();
            if(!json || !json->isObject()) {
                respond(callbackPtr, drogon::k400BadRequest);
                return nullptr;
            }
            return json;
        }

    public:
        void getOwnOne(const drogon::HttpRequestPtr &req, Callback &&callback, std::string &&stringId) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;
            const int id = parseId(stringId);
            if(!id)
                return respond(callbackPtr, drogon::k404NotFound);

            whenOwned(callbackPtr, userId, {{R::ownership.ownedIds, id}}, [this, req, callbackPtr, id] {
                this->getOne(req, forward(callbackPtr), std::to_string(id));
            });
        }

        void deleteOwnItem(const drogon::HttpRequestPtr &req, Callback &&callback, const std::string &stringId) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;
            const int id = parseId(stringId);
            if(!id)
                return respond(callbackPtr, drogon::k404NotFound);

            whenOwned(callbackPtr, userId, {{R::ownership.ownedIds, id}}, [this, req, callbackPtr, id] {
                this->deleteItem(req, forward(callbackPtr), std::to_string(id));
            });
        }

        void updateOwnItem(const drogon::HttpRequestPtr &req, Callback &&callback, const std::string &stringId) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;
            const int id = parseId(stringId);
            if(!id)
                return respond(callbackPtr, drogon::k404NotFound);
            const auto json = body(req, callbackPtr);
            if(!json)
                return;
            Claims claims{{R::ownership.ownedIds, id}};
            if(!claim(*json, userId, claims))
                return respond(callbackPtr, drogon::k400BadRequest);

            whenOwned(callbackPtr, userId, claims, [this, req, callbackPtr, id] {
                this->updateItem(req, forward(callbackPtr), std::to_string(id));
            });
        }

        void createOwnItem(const drogon::HttpRequestPtr &req, Callback &&callback) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;
            const auto json = body(req, callbackPtr);
            if(!json)
                return;
            Claims claims;
            if(!claim(*json, userId, claims))
                return respond(callbackPtr, drogon::k400BadRequest);

            whenOwned(callbackPtr, userId, claims, [this, req, callbackPtr] {
                this->createItem(req, forward(callbackPtr));
            });
        }

        void updateOwnItems(const drogon::HttpRequestPtr &req, Callback &&callback) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;
            const auto json = body(req, callbackPtr);
            if(!json)
                return;
            auto &items = (*json)["items"];
            if(!items.isArray() && !items.isNull())
                return respond(callbackPtr, drogon::k400BadRequest);
            Claims claims;
            for(auto &item: items) {
                if(!claim(item, userId, claims) || !item["id"].isInt() || item["id"].asInt() <= 0)
                    return respond(callbackPtr, drogon::k400BadRequest);
                claims.emplace_back(R::ownership.ownedIds, item["id"].asInt());
            }

            whenOwned(callbackPtr, userId, claims, [this, req, callbackPtr] {
                this->updateItems(req, forward(callbackPtr));
            });
        }

        void getOwnList(const drogon::HttpRequestPtr &req, Callback &&callback) const {
            const auto callbackPtr = std::make_shared<Callback>(std::move(callback));
            const int userId = currentUser(req, callbackPtr);
            if(!userId)
                return;

            // Parse the query first, so that it cannot overwrite the owner set below.
            req->getParameters();
            req->setParameter(R::ownership.listParameter, std::to_string(userId));
            this->getList(req, forward(callbackPtr));
        }
    };
}  // namespace api::v1

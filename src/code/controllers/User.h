#pragma once

#include "drogon/HttpController.h"
#include "OwnedCRUD.h"
#include "models/UserModel.h"

namespace api::v1 {
    class User final : public drogon::HttpController<User>, public OwnedCRUD<UserModel, User> {
    public:
        static inline const Ownership ownership{.ownedIds = owned::self};

        METHOD_LIST_BEGIN
        METHOD_ADD(User::getOwnOne,
                   "{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(User::deleteOwnItem,
                   "{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(User::updateOwnNotifications,
                   "{1}/notifications",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(User::getOneAdmin,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(User::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(User::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(User::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(User::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END

        // Only an owner makes an account an owner or takes that role away, see also the trigger on users.
        void createItem(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback) const override;
        void updateItem(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                        const std::string &stringId) const override;
        // A user with the notes, which getOne leaves out.
        void getOneAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                         std::string &&stringId) const;
        // {notify_orders, notify_drops, has_newsletter}: the caller's own switches, and nothing else of the account.
        void updateOwnNotifications(const drogon::HttpRequestPtr &req,
                                    std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                                    const std::string &stringId) const;
    };
}

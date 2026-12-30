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
        METHOD_ADD(User::getOne,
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
    };
}

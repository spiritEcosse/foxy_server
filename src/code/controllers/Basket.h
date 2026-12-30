#pragma once

#include "drogon/HttpController.h"
#include "OwnedCRUD.h"
#include "models/BasketModel.h"

namespace api::v1 {
    class Basket final : public drogon::HttpController<Basket>, public OwnedCRUD<BasketModel, Basket> {
    public:
        static inline const Ownership ownership{.ownedIds = owned::basket,
                                                .userField = "user_id",
                                                .listParameter = "user_id",
                                                .removableIds = owned::openBasket};

        METHOD_LIST_BEGIN
        METHOD_ADD(Basket::getOwnOne,
                   "{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Basket::updateOwnItem,
                   "{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Basket::createOwnItem,
                   "",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Basket::getOwnList,
                   "",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Basket::deleteOwnItem,
                   "{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Basket::getOne,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Basket::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Basket::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Basket::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Basket::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END
    };
}

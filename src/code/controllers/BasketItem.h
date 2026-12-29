#pragma once

#include "drogon/HttpController.h"
#include "OwnedCRUD.h"
#include "models/BasketItemModel.h"

namespace api::v1 {
    class BasketItem final : public drogon::HttpController<BasketItem>, public OwnedCRUD<BasketItemModel, BasketItem> {
    public:
        static inline const Ownership ownership{.ownedIds = owned::basketItem,
                                                .references = {{"basket_id", owned::basket}},
                                                .listParameter = "owner_id"};

        METHOD_LIST_BEGIN
        METHOD_ADD(BasketItem::getOwnOne,
                   "{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(BasketItem::updateOwnItems,
                   "items",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(BasketItem::createOwnItem,
                   "",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(BasketItem::getOwnList,
                   "",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(BasketItem::deleteOwnItem,
                   "{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(BasketItem::getOne,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(BasketItem::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(BasketItem::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(BasketItem::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(BasketItem::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END
    };
}

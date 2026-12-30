#pragma once

#include "drogon/HttpController.h"
#include "OwnedCRUD.h"
#include "models/AddressModel.h"

namespace api::v1 {
    class Address final : public drogon::HttpController<Address>, public OwnedCRUD<AddressModel, Address> {
    public:
        static inline const Ownership ownership{.ownedIds = owned::address,
                                                .userField = "user_id",
                                                .listParameter = "user_id"};

        METHOD_LIST_BEGIN
        METHOD_ADD(Address::createOwnItem,
                   "",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Address::updateOwnItem,
                   "{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Address::getOwnList,
                   "",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Address::getOne,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Address::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Address::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Address::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Address::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END
    };
}

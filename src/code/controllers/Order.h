#pragma once

#include "drogon/HttpController.h"
#include "OwnedCRUD.h"
#include "models/OrderModel.h"

namespace api::v1 {
    class Order final : public drogon::HttpController<Order>, public OwnedCRUD<OrderModel, Order> {
    public:
        static inline const Ownership ownership{
            .ownedIds = owned::order,
            .references = {{"basket_id", owned::basket}, {"address_id", owned::address}},
            .userField = "user_id",
            .listParameter = "user_id"};

        METHOD_LIST_BEGIN
        METHOD_ADD(Order::createOwnOrder,
                   "",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Order::getOwnList,
                   "",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Order::getOwnOne,
                   "{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::StorefrontFilter",
                   "api::v1::filters::CurrentUserFilter");
        METHOD_ADD(Order::getOneAdmin,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Order::updateStatus,
                   "admin/{1}/status",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Order::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Order::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Order::getListAdmin,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Order::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END

        // Moves an order to its next stage: {status, tracking_carrier, tracking_number, refund_reference, note}.
        void updateStatus(const drogon::HttpRequestPtr &req,
                          std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                          const std::string &stringId) const;

        // Creates an order for a basket of the user: only the basket and the address come from the body,
        // the amounts follow from the items and the latest financial details, and the state is that of a new order.
        void createOwnOrder(const drogon::HttpRequestPtr &req,
                            std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        void getOneAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                         std::string &&) const;
        void getListAdmin(const drogon::HttpRequestPtr &req,
                          std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
    };
}

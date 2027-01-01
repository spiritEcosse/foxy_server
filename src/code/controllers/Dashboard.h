#pragma once

#include "drogon/HttpController.h"
#include "BaseCRUD.h"
#include "models/OrderModel.h"

namespace api::v1 {
    // What the admin's first screen shows, over all time.
    class Dashboard final : public drogon::HttpController<Dashboard>, public BaseCRUD<OrderModel, Dashboard> {
    public:
        METHOD_LIST_BEGIN
        METHOD_ADD(Dashboard::getOneAdmin,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END

        void getOneAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
    };
}

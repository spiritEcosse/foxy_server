#pragma once

#include <drogon/drogon.h>
#include "drogon/HttpController.h"
#include "BaseCRUD.h"
#include "models/ItemModel.h"

namespace api::v1 {

    class Item final : public drogon::HttpController<Item>, public BaseCRUD<ItemModel, Item> {
    public:
        METHOD_LIST_BEGIN
        METHOD_ADD(Item::getList, "", drogon::Get, drogon::Options);
        METHOD_ADD(Item::getOne, "{1}", drogon::Get, drogon::Options);
        METHOD_ADD(Item::getRelated, "{1}/related", drogon::Get, drogon::Options);
        METHOD_ADD(Item::getListAdmin,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Item::getOneAdmin,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Item::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Item::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Item::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END
        // Declared here although the base class does the work: Drogon makes an object of the class that the handler
        // belongs to, and an inherited one would run without this controller's overrides.
        void getList(const drogon::HttpRequestPtr &req,
                     std::function<void(const drogon::HttpResponsePtr &)> &&callback) const override;
        void getListAdmin(const drogon::HttpRequestPtr &req,
                          std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
        void getOne(const drogon::HttpRequestPtr &req,
                    std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                    std::string &&stringId) const override;
        void getOneAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                         std::string &&stringId) const;
        void getRelated(const drogon::HttpRequestPtr &req,
                        std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                        std::string &&stringId) const;
        std::map<std::string, std::string, std::less<>>
        convertSafeStringMapToStdMap(const drogon::SafeStringMap<std::string> &safeMap) const override;
    };
}

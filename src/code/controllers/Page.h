#pragma once

#include "drogon/HttpController.h"
#include "BaseCRUD.h"
#include "models/PageModel.h"

namespace api::v1 {
    class Page final : public drogon::HttpController<Page>, public BaseCRUD<PageModel, Page> {
    public:
        METHOD_LIST_BEGIN
        METHOD_ADD(Page::getPublicList, "", drogon::Get, drogon::Options);
        METHOD_ADD(Page::getOne, "{1}", drogon::Get, drogon::Options);
        METHOD_ADD(Page::getOneAdmin,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Page::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Page::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Page::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Page::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END

        // Live pages only, by id or slug.
        void getOne(const drogon::HttpRequestPtr &req,
                    std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                    std::string &&stringId) const override;
        void getOneAdmin(const drogon::HttpRequestPtr &req,
                         std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                         std::string &&stringId) const;
        void getPublicList(const drogon::HttpRequestPtr &req,
                           std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
    };
}

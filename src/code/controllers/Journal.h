#pragma once

#include "drogon/HttpController.h"
#include "BaseCRUD.h"
#include "models/JournalPostModel.h"

namespace api::v1 {
    class Journal final : public drogon::HttpController<Journal>, public BaseCRUD<JournalPostModel, Journal> {
    public:
        METHOD_LIST_BEGIN
        METHOD_ADD(Journal::getPublicList, "", drogon::Get, drogon::Options);
        METHOD_ADD(Journal::getPublicOne, "{1}", drogon::Get, drogon::Options);
        METHOD_ADD(Journal::getOne,
                   "admin/{1}",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Journal::updateItem,
                   "admin/{1}",
                   drogon::Put,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Journal::createItem,
                   "admin",
                   drogon::Post,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Journal::getList,
                   "admin",
                   drogon::Get,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_ADD(Journal::deleteItem,
                   "admin/{1}",
                   drogon::Delete,
                   drogon::Options,
                   "api::v1::filters::JwtGoogleFilter",
                   "api::v1::filters::AdminFilter");
        METHOD_LIST_END

        // By id or slug.
        void getPublicOne(const drogon::HttpRequestPtr &req,
                          std::function<void(const drogon::HttpResponsePtr &)> &&callback,
                          std::string &&stringId) const;
        void getPublicList(const drogon::HttpRequestPtr &req,
                           std::function<void(const drogon::HttpResponsePtr &)> &&callback) const;
    };
}

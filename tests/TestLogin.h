#pragma once

#include "TestAuthorization.h"

class LoginTest : public AuthorizationTest {
public:
    void expectBadRequest(const std::string &body, const drogon::ContentType type = drogon::CT_APPLICATION_JSON) {
        for(const auto *const path: {"/api/v1/auth/google_login", "/api/v1/auth/admin/google_login"}) {
            const auto req = drogon::HttpRequest::newHttpRequest();
            req->setMethod(drogon::Post);
            req->setPath(path);
            req->setContentTypeCode(type);
            req->setBody(body);
            const auto [result, resp] = client->sendRequest(req, 10);
            ASSERT_EQ(result, drogon::ReqResult::Ok) << path << " " << body;
            EXPECT_EQ(resp->getStatusCode(), drogon::k400BadRequest) << path << " " << body;
        }
    }
};

TEST_F(LoginTest, EmptyBodyIsRejected) {
    expectBadRequest("");
}

TEST_F(LoginTest, BodyThatIsNotJsonIsRejected) {
    expectBadRequest("credentials=admin-token", drogon::CT_APPLICATION_X_FORM);
    expectBadRequest("{");
}

TEST_F(LoginTest, BodyWithoutCredentialsStringIsRejected) {
    for(const auto *const body: {"null", "[]", "{}", R"({"credentials":{}})", R"({"credentials":1})"}) {
        expectBadRequest(body);
    }
}

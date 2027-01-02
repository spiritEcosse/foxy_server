#pragma once

#include "TestOrderStatus.h"

// Roles, account status, notification preferences and deleting an account. "admin-token" is user 1,
// "shopper-token" user 2; order 2 of the fixtures belongs to user 2 and is shipped to address 2.
class UserAccountTest : public OrderStatusTest {
public:
    static Json::Value person(const std::string &email) {
        Json::Value body;
        body["email"] = email;
        body["first_name"] = "Ada";
        body["last_name"] = "Painter";
        return body;
    }

    Json::Value createUser(const Json::Value &body) {
        const auto resp = call(drogon::Post, "/api/v1/user/admin", body, admin);
        EXPECT_EQ(resp->getStatusCode(), drogon::k201Created) << body.toStyledString();
        const auto json = resp->getJsonObject();
        return json ? *json : Json::Value();
    }

    drogon::HttpStatusCode updateUser(const int id, const Json::Value &body) {
        return call(drogon::Put, fmt::format("/api/v1/user/admin/{}", id), body, admin)->getStatusCode();
    }

    Json::Value user(const int id) {
        return read(fmt::format("/api/v1/user/admin/{}", id));
    }

    // Through the database: no request can make the first owner.
    static void makeOwner(const int id) {
        sql(fmt::format(R"(UPDATE "user" SET role = 'owner' WHERE id = {})", id));
    }

    static int owners() {
        return count(R"(SELECT count(*)::integer FROM "user" WHERE role = 'owner' AND is_admin)");
    }

    static void sql(const std::string &statement) {
        std::promise<void> done;
        drogon::app().getLoop()->queueInLoop([&statement, &done]() {
            drogon::app().getFastDbClient("default")->execSqlAsync(
                statement,
                [&done](const drogon::orm::Result &) {
                    done.set_value();
                },
                [&done](const drogon::orm::DrogonDbException &e) {
                    ADD_FAILURE() << e.base().what();
                    done.set_value();
                });
        });
        done.get_future().get();
    }

    static int count(const std::string &query) {
        std::promise<int> result;
        drogon::app().getLoop()->queueInLoop([&query, &result]() {
            drogon::app().getFastDbClient("default")->execSqlAsync(
                query,
                [&result](const drogon::orm::Result &rows) {
                    result.set_value(rows[0][0].as<int>());
                },
                [&result](const drogon::orm::DrogonDbException &e) {
                    ADD_FAILURE() << e.base().what();
                    result.set_value(-1);
                });
        });
        return result.get_future().get();
    }

    drogon::HttpStatusCode logIn(const std::string &path, const std::string &token) {
        Json::Value body;
        body["credentials"] = token;
        return call(drogon::Post, path, body, "")->getStatusCode();
    }
};

TEST_F(UserAccountTest, AdminSetsRoleStatusAndNotes) {
    auto body = person("ada@example.com");
    body["role"] = "editor";
    body["status"] = "suspended";
    body["notes"] = "Collects seascapes";
    const auto created = createUser(body);
    expectValues(created, body);

    expectValues(user(created["id"].asInt()), body);
}

TEST_F(UserAccountTest, ANewUserIsAnInvitedCustomer) {
    const auto created = createUser(person("new@example.com"));

    EXPECT_EQ(created["role"].asString(), "customer");
    EXPECT_EQ(created["status"].asString(), "invited");
    EXPECT_EQ(created["notes"].asString(), "");
    EXPECT_FALSE(created["is_admin"].asBool());
    EXPECT_TRUE(created["notify_orders"].asBool());
    EXPECT_TRUE(created["notify_drops"].asBool());
    EXPECT_FALSE(created["has_newsletter"].asBool());
    EXPECT_TRUE(created["birthday"].isNull());
}

TEST_F(UserAccountTest, RoleAndAdminFlagFollowEachOther) {
    const int id = createUser(person("roles@example.com"))["id"].asInt();
    auto body = person("roles@example.com");

    body["role"] = "admin";
    ASSERT_EQ(updateUser(id, body), drogon::k200OK);
    EXPECT_TRUE(user(id)["is_admin"].asBool());

    body["role"] = "editor";
    ASSERT_EQ(updateUser(id, body), drogon::k200OK);
    EXPECT_FALSE(user(id)["is_admin"].asBool()) << "an editor has no admin access until roles limit what it can do";

    body.removeMember("role");
    body["is_admin"] = true;
    ASSERT_EQ(updateUser(id, body), drogon::k200OK);
    EXPECT_EQ(user(id)["role"].asString(), "admin");

    body["is_admin"] = false;
    ASSERT_EQ(updateUser(id, body), drogon::k200OK);
    EXPECT_EQ(user(id)["role"].asString(), "customer");

    auto flagged = person("flagged@example.com");
    flagged["is_admin"] = true;
    EXPECT_EQ(createUser(flagged)["role"].asString(), "admin");
    makeOwner(1);
    auto owner = person("owner@example.com");
    owner["role"] = "owner";
    EXPECT_TRUE(createUser(owner)["is_admin"].asBool());
}

TEST_F(UserAccountTest, AnUpdateKeepsWhatItDoesNotMention) {
    auto body = person("kept@example.com");
    body["role"] = "admin";
    body["status"] = "active";
    body["notes"] = "Keep me";
    body["has_newsletter"] = true;
    body["notify_drops"] = false;
    body["birthday"] = "1990-05-05";
    const int id = createUser(body)["id"].asInt();

    ASSERT_EQ(updateUser(id, person("kept@example.com")), drogon::k200OK);

    auto expected = body;
    expected["is_admin"] = true;
    expectValues(user(id), expected);
}

TEST_F(UserAccountTest, UnknownRoleOrStatusIsRejected) {
    for(const auto *const field: {"role", "status"}) {
        auto body = person("rejected@example.com");
        body[field] = "king";
        const auto resp = call(drogon::Post, "/api/v1/user/admin", body, admin);
        ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest) << field;
        EXPECT_TRUE((*resp->getJsonObject()).isMember(field)) << field;
    }
}

TEST_F(UserAccountTest, AUserDoesNotSeeTheNotes) {
    sql(R"(UPDATE "user" SET notes = 'Studio only' WHERE id = 2)");

    const auto own = read("/api/v1/user/2", shopper);
    EXPECT_FALSE(own.isMember("notes")) << own.toStyledString();
    EXPECT_TRUE(own["notify_orders"].asBool());
    EXPECT_EQ(user(2)["notes"].asString(), "Studio only");
    EXPECT_EQ(read("/api/v1/order/admin/2")["user"].toStyledString().find("Studio only"), std::string::npos);
}

TEST_F(UserAccountTest, AUserChangesOwnNotificationPreferencesOnly) {
    Json::Value body;
    body["notify_orders"] = false;
    body["has_newsletter"] = true;
    body["role"] = "owner";
    body["is_admin"] = true;
    body["email"] = "someone@else.example";

    const auto resp = call(drogon::Put, "/api/v1/user/2/notifications", body);
    ASSERT_EQ(resp->getStatusCode(), drogon::k200OK);

    const auto own = user(2);
    EXPECT_FALSE(own["notify_orders"].asBool());
    EXPECT_TRUE(own["notify_drops"].asBool());
    EXPECT_TRUE(own["has_newsletter"].asBool());
    EXPECT_EQ(own["role"].asString(), "customer");
    EXPECT_FALSE(own["is_admin"].asBool());
    EXPECT_EQ(own["email"].asString(), "user2@example.com");
    EXPECT_FALSE((*resp->getJsonObject()).isMember("notes"));

    EXPECT_EQ(call(drogon::Put, "/api/v1/user/1/notifications", body)->getStatusCode(), drogon::k404NotFound);
    body.clear();
    body["notify_drops"] = "no";
    EXPECT_EQ(call(drogon::Put, "/api/v1/user/2/notifications", body)->getStatusCode(), drogon::k400BadRequest);
    EXPECT_EQ(call(drogon::Put, "/api/v1/user/2/notifications", Json::objectValue)->getStatusCode(),
              drogon::k400BadRequest);
}

TEST_F(UserAccountTest, ASuspendedAccountIsShutOut) {
    ASSERT_EQ(logIn("/api/v1/auth/google_login", shopper), drogon::k200OK);
    sql(R"(UPDATE "user" SET status = 'suspended')");

    EXPECT_EQ(call(drogon::Get, "/api/v1/address")->getStatusCode(), drogon::k403Forbidden);
    EXPECT_EQ(call(drogon::Get, "/api/v1/user/admin", Json::nullValue, admin)->getStatusCode(), drogon::k403Forbidden);
    EXPECT_EQ(logIn("/api/v1/auth/google_login", shopper), drogon::k403Forbidden);
    EXPECT_NE(logIn("/api/v1/auth/admin/google_login", admin), drogon::k200OK);
    EXPECT_EQ(count(R"(SELECT count(*)::integer FROM "user" WHERE status = 'suspended')"), 2);
}

TEST_F(UserAccountTest, AnInvitedUserBecomesActiveByLoggingIn) {
    sql(R"(UPDATE "user" SET status = 'invited' WHERE id = 2)");

    ASSERT_EQ(logIn("/api/v1/auth/google_login", shopper), drogon::k200OK);

    EXPECT_EQ(user(2)["status"].asString(), "active");
}

TEST_F(UserAccountTest, DeletingAnAccountKeepsWhatItsOrdersNeed) {
    sql("INSERT INTO address (address, country_id, city, zipcode, user_id) VALUES ('Spare', 1, 'City', '1', 2)");
    sql(R"(UPDATE "user" SET notes = 'x', has_newsletter = true, birthday = '2000-02-02' WHERE id = 2)");

    ASSERT_EQ(call(drogon::Delete, "/api/v1/user/2")->getStatusCode(), drogon::k204NoContent);

    const auto order = read("/api/v1/order/admin/2");
    EXPECT_EQ(order["address"]["address"].asString(), "Address2");
    EXPECT_EQ(order["user"]["first_name"].asString(), "User");
    EXPECT_EQ(order["user"]["email"].asString(), "deleted-2@deleted.invalid");
    EXPECT_FALSE(order["user"]["has_newsletter"].asBool());
    EXPECT_TRUE(order["user"]["birthday"].isNull());
    EXPECT_EQ(user(2)["notes"].asString(), "");
    EXPECT_EQ(count("SELECT count(*)::integer FROM address WHERE user_id = 2"), 1);
    EXPECT_EQ(count("SELECT count(*)::integer FROM review WHERE user_id = 2"), 0);
    EXPECT_EQ(count("SELECT count(*)::integer FROM basket WHERE user_id = 2"), 1) << "only the ordered one";
    EXPECT_EQ(call(drogon::Get, "/api/v1/address")->getStatusCode(), drogon::k403Forbidden);

    // Signing in again with the same Google account starts a new one.
    ASSERT_EQ(logIn("/api/v1/auth/google_login", shopper), drogon::k200OK);
    EXPECT_EQ(count(R"(SELECT count(*)::integer FROM "user" WHERE email = 'user2@example.com' AND id <> 2)"), 1);
}

TEST_F(UserAccountTest, AnAccountWithoutOrdersIsRemoved) {
    const int id = createUser(person("gone@example.com"))["id"].asInt();
    const auto path = fmt::format("/api/v1/user/admin/{}", id);

    ASSERT_EQ(call(drogon::Delete, path, Json::nullValue, admin)->getStatusCode(), drogon::k204NoContent);

    EXPECT_EQ(call(drogon::Get, path, Json::nullValue, admin)->getStatusCode(), drogon::k404NotFound);
    EXPECT_EQ(call(drogon::Delete, path, Json::nullValue, admin)->getStatusCode(), drogon::k404NotFound);
}

TEST_F(UserAccountTest, TheOwnerCannotBeDeleted) {
    sql(R"(UPDATE "user" SET role = 'owner' WHERE id = 2)");

    EXPECT_EQ(call(drogon::Delete, "/api/v1/user/2")->getStatusCode(), drogon::k409Conflict);
    EXPECT_EQ(call(drogon::Delete, "/api/v1/user/admin/2", Json::nullValue, admin)->getStatusCode(),
              drogon::k409Conflict);
    EXPECT_EQ(user(2)["email"].asString(), "user2@example.com");
    EXPECT_EQ(count("SELECT count(*)::integer FROM basket WHERE user_id = 2"), 3);
}

TEST_F(UserAccountTest, AdminSearchesByNameOrEmailAndFiltersStaff) {
    auto body = person("ada@example.com");
    body["role"] = "editor";
    const int ada = createUser(body)["id"].asInt();

    const auto users = [this](const Parameters &parameters) {
        const auto json = get("/api/v1/user/admin", parameters, admin);
        const auto rows = ids(json["data"]);
        EXPECT_EQ(json["total"].asUInt(), rows.size()) << json.toStyledString();
        return std::set<int>(rows.begin(), rows.end());
    };

    EXPECT_EQ(users({{"q", "ada painter"}}), std::set<int>({ada}));
    EXPECT_EQ(users({{"q", "USER2@"}}), std::set<int>({2}));
    EXPECT_TRUE(users({{"q", "%"}}).empty());
    EXPECT_EQ(users({{"role", "staff"}}), std::set<int>({1, ada}));
    EXPECT_EQ(users({{"role", "customer"}}), std::set<int>({2}));
}

TEST_F(UserAccountTest, AnAdminCannotGrantOwnership) {
    auto created = person("usurper@example.com");
    created["role"] = "owner";
    EXPECT_EQ(call(drogon::Post, "/api/v1/user/admin", created, admin)->getStatusCode(), drogon::k403Forbidden);

    auto body = person("user2@example.com");
    body["role"] = "owner";
    EXPECT_EQ(updateUser(2, body), drogon::k403Forbidden);
    body["is_admin"] = true;
    EXPECT_EQ(updateUser(2, body), drogon::k403Forbidden);

    auto own = person("user1@example.com");
    own["role"] = "owner";
    EXPECT_EQ(updateUser(1, own), drogon::k403Forbidden);

    EXPECT_EQ(owners(), 0);
    EXPECT_EQ(count(R"(SELECT count(*)::integer FROM "user")"), 2);
    EXPECT_EQ(updateUser(999, body), drogon::k404NotFound);
}

TEST_F(UserAccountTest, AnAdminCannotRevokeOwnership) {
    makeOwner(2);

    for(const auto *const role: {"admin", "editor", "customer"}) {
        auto body = person("user2@example.com");
        body["role"] = role;
        EXPECT_EQ(updateUser(2, body), drogon::k403Forbidden) << role;
    }
    auto flagged = person("user2@example.com");
    flagged["is_admin"] = false;
    EXPECT_EQ(updateUser(2, flagged), drogon::k403Forbidden) << "through the flag alone";
    flagged["role"] = "owner";
    EXPECT_EQ(updateUser(2, flagged), drogon::k403Forbidden) << "through the flag beside the unchanged role";

    EXPECT_EQ(owners(), 1);
    EXPECT_EQ(call(drogon::Delete, "/api/v1/user/admin/2", Json::nullValue, admin)->getStatusCode(),
              drogon::k409Conflict);
}

TEST_F(UserAccountTest, AnAdminChangesTheRestOfAnOwnersAccount) {
    makeOwner(2);
    auto body = person("moved@example.com");
    body["role"] = "owner";
    body["is_admin"] = true;
    body["status"] = "suspended";
    body["notes"] = "Away";

    ASSERT_EQ(updateUser(2, body), drogon::k200OK);

    expectValues(user(2), body);
}

TEST_F(UserAccountTest, AnOwnerGrantsAndRevokesOwnership) {
    makeOwner(1);

    auto created = person("partner@example.com");
    created["role"] = "owner";
    const int partner = createUser(created)["id"].asInt();
    EXPECT_EQ(owners(), 2);

    auto body = person("user2@example.com");
    body["role"] = "owner";
    ASSERT_EQ(updateUser(2, body), drogon::k200OK);
    EXPECT_EQ(owners(), 3);

    body["role"] = "editor";
    ASSERT_EQ(updateUser(2, body), drogon::k200OK);

    body = person("partner@example.com");
    body["is_admin"] = false;
    ASSERT_EQ(updateUser(partner, body), drogon::k200OK);
    EXPECT_EQ(user(partner)["role"].asString(), "customer");
    EXPECT_EQ(owners(), 1);
}

TEST_F(UserAccountTest, TheLastOwnerKeepsTheRole) {
    makeOwner(1);

    auto body = person("user1@example.com");
    body["role"] = "admin";
    const auto resp = call(drogon::Put, "/api/v1/user/admin/1", body, admin);
    ASSERT_EQ(resp->getStatusCode(), drogon::k409Conflict);
    EXPECT_TRUE((*resp->getJsonObject()).isMember("error"));
    body.removeMember("role");
    body["is_admin"] = false;
    EXPECT_EQ(updateUser(1, body), drogon::k409Conflict);
    EXPECT_EQ(owners(), 1);

    makeOwner(2);
    EXPECT_EQ(updateUser(1, body), drogon::k200OK);
    EXPECT_EQ(owners(), 1);
}

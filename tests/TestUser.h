#pragma once

#include "BaseTestClass.h"
#include "controllers/User.h"

#include <gtest/gtest.h>

class UserControllerTest : public BaseTestClass<UserControllerTest, api::v1::User> {
    static void setAccount(Json::Value &user,
                           const std::string &role,
                           const std::string &status,
                           const std::string &notes,
                           const bool notify) {
        user["role"] = role;
        user["status"] = status;
        user["notes"] = notes;
        user["notify_orders"] = notify;
        user["notify_drops"] = notify;
    }

    void setupExpectedValues() override {
        optionalKeys = {"birthday", "role", "status", "notes", "notify_orders", "notify_drops"};
        setAccount(expectedValues, "editor", "active", "mock notes", false);
        expectedValues["email"] = "mock email";
        expectedValues["first_name"] = "mock first name";
        expectedValues["last_name"] = "mock last name";
        expectedValues["birthday"] = "2024-01-14";
    }

    void setupUpdatedValues() override {
        setAccount(updatedValues, "admin", "suspended", "new mock notes", true);
        updatedValues["email"] = "new mock email";
        updatedValues["first_name"] = "new mock first name";
        updatedValues["last_name"] = "new mock last name";
        updatedValues["birthday"] = "2024-01-14";
    }

    void setupGetOneValues() override {
        getOneValues["birthday"] = "2000-01-01";
        getOneValues["email"] = "user1@example.com";
        getOneValues["first_name"] = "User";
        getOneValues["has_newsletter"] = true;
        getOneValues["id"] = 1;
        getOneValues["is_admin"] = false;
        getOneValues["last_name"] = "One";
    }

    void setupGetListValues() override {
        getListValues["_page"] = 1;
        getListValues["total"] = 2;

        Json::Value data = Json::arrayValue;

        Json::Value entry1;
        entry1["birthday"] = "2000-02-02";
        entry1["email"] = "user2@example.com";
        entry1["first_name"] = "User";
        entry1["has_newsletter"] = false;
        entry1["id"] = 2;
        entry1["is_admin"] = false;
        entry1["last_name"] = "Two";

        Json::Value entry2;
        entry2["birthday"] = "2000-01-01";
        entry2["email"] = "user1@example.com";
        entry2["first_name"] = "User";
        entry2["has_newsletter"] = true;
        entry2["id"] = 1;
        entry2["is_admin"] = false;
        entry2["last_name"] = "One";

        data.append(entry1);
        data.append(entry2);

        getListValues["data"] = data;
    }
};

TEST_F(UserControllerTest, Create200) {
    testCreate200();
}

TEST_F(UserControllerTest, EmptyBody400) {
    testEmptyBody400();
}

TEST_F(UserControllerTest, RequiredFields400) {
    testRequiredFields400();
}

TEST_F(UserControllerTest, Delete204) {
    testDelete204();
}

TEST_F(UserControllerTest, Update200) {
    testUpdate200();
}

TEST_F(UserControllerTest, GetOne200) {
    testGetOne200();
}

TEST_F(UserControllerTest, GetList200) {
    testGetList200();
}

TEST_F(UserControllerTest, GetOne404) {
    testGetOne404();
}

TEST_F(UserControllerTest, testDeleteItems) {
    testDeleteItems();
}

TEST_F(UserControllerTest, testCreateItems) {
    testCreateItems();
}

TEST_F(UserControllerTest, testUpdateItems) {
    testUpdateItems();
}

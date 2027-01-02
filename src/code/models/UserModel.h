#pragma once

#include <string>
#include <chrono>
#include <drogon/drogon.h>
#include "models/BaseModel.h"

namespace api::v1 {
    class UserModel final : public BaseModel<UserModel> {
    public:
        using BaseModel::BaseModel;

        static const inline std::string tableName = "user";

        struct Field : BaseModel::Field {
            static inline const auto email = makeField("email");
            static inline const auto firstName = makeField("first_name");
            static inline const auto lastName = makeField("last_name");
            static inline const auto birthday = makeField("birthday");
            static inline const auto hasNewsletter = makeField("has_newsletter");
            static inline const auto isAdmin = makeField("is_admin");
            static inline const auto role = makeField("role");
            static inline const auto status = makeField("status");
            static inline const auto notes = makeField("notes");
            static inline const auto notifyOrders = makeField("notify_orders");
            static inline const auto notifyDrops = makeField("notify_drops");

            Field() : BaseModel::Field() {
                constexpr std::array fields{&email,
                                            &firstName,
                                            &lastName,
                                            &birthday,
                                            &hasNewsletter,
                                            &isAdmin,
                                            &role,
                                            &status,
                                            &notes,
                                            &notifyOrders,
                                            &notifyDrops};
                registerFields(fields);
            }
        };

        std::string email;
        std::string firstName;
        std::string lastName;
        std::string birthday;
        bool hasNewsletter{};
        bool isAdmin{};
        // "owner" and "admin" are the roles with admin access, see the migration.
        std::string role = "customer";
        // Someone added by the studio is invited until the first sign-in.
        std::string status = "invited";
        // Read and written by administrators only.
        std::string notes;
        bool notifyOrders = true;
        bool notifyDrops = true;
        // Set on the model that builds an update for somebody who is not an owner: the database then refuses to let
        // that update grant or revoke the owner role.
        bool keepOwnerRole = false;

        explicit UserModel(const Json::Value &json) : BaseModel(json) {
            email = json[Field::email.getFieldName()].asString();
            firstName = json[Field::firstName.getFieldName()].asString();
            lastName = json[Field::lastName.getFieldName()].asString();

            readText(json, Field::birthday, birthday);
            readText(json, Field::notes, notes);
            readChoice(json, Field::role, {"owner", "admin", "editor", "customer"}, role);
            readChoice(json, Field::status, {"active", "invited", "suspended"}, status);
            readFlag(json, Field::isAdmin, isAdmin);
            readFlag(json, Field::hasNewsletter, hasNewsletter);
            readFlag(json, Field::notifyOrders, notifyOrders);
            readFlag(json, Field::notifyDrops, notifyDrops);

            validateField(Field::email.getFieldName(), email, missingFields);
            validateField(Field::firstName.getFieldName(), firstName, missingFields);
            validateField(Field::lastName.getFieldName(), lastName, missingFields);
        }

        // The account of someone signing in with Google.
        explicit UserModel(const Json::Value &json, [[maybe_unused]] bool google) : BaseModel(json), status("active") {
            email = json[Field::email.getFieldName()].asString();
            firstName = json["given_name"].asString();
            lastName = json["family_name"].asString();

            validateField(Field::email.getFieldName(), email, missingFields);
            validateField(Field::firstName.getFieldName(), firstName, missingFields);
            validateField(Field::lastName.getFieldName(), lastName, missingFields);
        }

        [[nodiscard]] SetMapFieldTypes getObjectValues() const;
        [[nodiscard]] std::string updateGuard() const override;
        // The notes are for the admin, so this leaves them out.
        [[nodiscard]] std::string fieldsJsonObject() override;
        [[nodiscard]] std::string writtenJsonObject() override;
        // Deleting goes through delete_account(), which keeps what orders need.
        [[nodiscard]] std::string sqlDelete(int id) override;
        [[nodiscard]] std::string sqlDeleteMultiple(const std::vector<int> &ids) override;
        // Adds "q" (name or email) and "role=staff" (everybody but customers).
        static void applyFilters(QuerySet<UserModel> &qs,
                                 QuerySet<UserModel> &qsCount,
                                 const std::map<std::string, std::string, std::less<>> &params);
        [[nodiscard]] std::string sqlGetOrCreateUser();
        [[nodiscard]] static JoinMap joinMap();
    };
}

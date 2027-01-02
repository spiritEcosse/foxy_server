#pragma once

#include <unordered_map>
#include "models/BaseModelImpl.h"
#include "utils/request/Request.h"
#include <algorithm>
#include <set>

namespace api::v1 {

    template<class T>
    class BaseModel : public BaseModelImpl {
    public:
        using BaseModelImpl::BaseModelImpl;

        struct Field {
            static inline const auto id = BaseField("id", T::tableName);
            static inline const auto createdAt = BaseField("created_at", T::tableName);
            static inline const auto updatedAt = BaseField("updated_at", T::tableName);
            AllFields allFields = {{id.getFieldName(), &id},
                                   {createdAt.getFieldName(), &createdAt},
                                   {updatedAt.getFieldName(), &updatedAt}};

            template<std::size_t N>
            void registerFields(const std::array<const BaseField *, N> &fields) {
                std::ranges::for_each(fields, [this](const BaseField *field) {
                    allFields.try_emplace(field->getFieldName(), field);
                });
            }

            static auto makeField(const char *name) {
                return BaseField(name, T::tableName);
            }
        };

        Json::Value missingFields;
        // Columns that the body of this record does not mention, so that an update leaves them as they are.
        std::set<const BaseField *> keptFields;
        std::chrono::system_clock::time_point updatedAt;
        std::chrono::system_clock::time_point createdAt;
        int id = 0;

        explicit BaseModel(const Json::Value &json);

        using ValueVariant = std::variant<int,
                                          bool,
                                          std::vector<std::string>,
                                          std::string,
                                          std::nullopt_t,
                                          std::chrono::time_point<std::chrono::system_clock>>;
        using SetMapFieldTypes = std::vector<std::pair<const BaseField *, ValueVariant>>;
        [[nodiscard]] virtual std::string sqlInsertMultiple(const std::vector<T> &items);
        [[nodiscard]] virtual std::string sqlInsertSingle(const T &item);
        // The value as it stands in a statement: quoted, or the keyword Null when there is none.
        [[nodiscard]] std::string variantToSqlString(const auto &arg);
        [[nodiscard]] virtual std::string sqlInsert(const T &item);
        [[nodiscard]] virtual std::string sqlUpdateMultiple(const std::vector<T> &items);
        [[nodiscard]] static QuerySet<T> qsCount();
        [[nodiscard]] static QuerySet<T> qsPage(int page, int limit);
        virtual void sqlUpdateSingle(const T &item, TransparentMap &uniqueColumns);
        [[nodiscard]] virtual std::string sqlUpdate(T &&item);

        // A further condition of an update, starting with " AND ".
        [[nodiscard]] virtual std::string updateGuard() const {
            return {};
        }

        [[nodiscard]] static std::string
        sqlSelectList(int page, int limit, const std::map<std::string, std::string, std::less<>> &params);
        [[nodiscard]] virtual std::string sqlSelectOne(const BaseField *field,
                                                       std::string &&value,
                                                       const std::map<std::string, std::string, std::less<>> &params);
        [[nodiscard]] virtual std::string fieldsToString();
        [[nodiscard]] virtual std::string fieldsJsonObject();
        // What an insert or an update answers with.
        [[nodiscard]] virtual std::string writtenJsonObject();
        [[nodiscard]] virtual std::string sqlDelete(int id);
        [[nodiscard]] virtual std::string sqlDeleteMultiple(const std::vector<int> &ids);

        [[nodiscard]] static std::vector<const BaseField *> allSetFields();
        // allSetFields() without one that not everybody may see.
        [[nodiscard]] static std::vector<const BaseField *> allSetFieldsExcept(const BaseField &hidden);
        static void applyFilters(QuerySet<T> &qs,
                                 QuerySet<T> &qsCount,
                                 const std::map<std::string, std::string, std::less<>> &params);

    protected:
        // The value of an optional field, or nullptr, noting the field as kept, when the body does not mention it.
        [[nodiscard]] const Json::Value *optionalValue(const Json::Value &json, const BaseField &field);
        void readText(const Json::Value &json, const BaseField &field, std::string &target);
        void readFlag(const Json::Value &json, const BaseField &field, bool &target);
        // One of the given words. null and "" mean that nothing was chosen: a new record gets the default that
        // target holds, an update keeps what is stored.
        void readChoice(const Json::Value &json,
                        const BaseField &field,
                        std::initializer_list<std::string_view> choices,
                        std::string &target);
        [[nodiscard]] static std::string jsonObjectOf(const std::vector<const BaseField *> &fields);
    };
}

#include "models/BaseModel.inl"

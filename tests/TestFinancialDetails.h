#pragma once

#include "TestAuthorization.h"

#include "BaseTestClass.h"
#include "controllers/FinancialDetails.h"

#include <gtest/gtest.h>

class FinancialDetailsControllerTest : public BaseTestClass<FinancialDetailsControllerTest, api::v1::FinancialDetails> {
    void setupExpectedValues() override {
        expectedValues["tax_rate"] = 0.15;
        expectedValues["gateway"] = "PayPal";
        expectedValues["gateway_merchant_id"] = "merchant123";
        expectedValues["merchant_id"] = "merchant001";
        expectedValues["merchant_name"] = "Merchant One";
    }

    void setupUpdatedValues() override {
        updatedValues["tax_rate"] = 0.10;
        updatedValues["gateway"] = "Stripe";
        updatedValues["gateway_merchant_id"] = "merchant456";
        updatedValues["merchant_id"] = "merchant002";
        updatedValues["merchant_name"] = "Merchant Two";
    }

    void setupGetOneValues() override {
        getOneValues["tax_rate"] = 0.15;
        getOneValues["gateway"] = "PayPal";
        getOneValues["gateway_merchant_id"] = "merchant123";
        getOneValues["merchant_id"] = "merchant001";
        getOneValues["merchant_name"] = "Merchant One";
    }

    void setupGetListValues() override {
        getListValues["_page"] = 1;
        getListValues["total"] = 2;

        Json::Value data = Json::arrayValue;

        // Entry 1
        Json::Value entry1;
        entry1["gateway"] = "Stripe";
        entry1["gateway_merchant_id"] = "merchant456";
        entry1["merchant_id"] = "merchant002";
        entry1["merchant_name"] = "Merchant Two";
        entry1["tax_rate"] = 0.10;
        entry1["id"] = 2;

        // Entry 2
        Json::Value entry2;
        entry2["gateway"] = "PayPal";
        entry2["gateway_merchant_id"] = "merchant123";
        entry2["merchant_id"] = "merchant001";
        entry2["merchant_name"] = "Merchant One";
        entry2["tax_rate"] = 0.15;
        entry2["id"] = 1;

        data.append(entry1);
        data.append(entry2);

        getListValues["data"] = data;
    }

protected:
    // Creates a record with this tax rate, or updates the record with this id.
    drogon::HttpResponsePtr writeTaxRate(const Json::Value &taxRate, const int id = 0) {
        setupUpdatedValues();
        updatedValues["tax_rate"] = taxRate;
        const auto request = drogon::HttpRequest::newHttpRequest();
        request->setContentTypeCode(drogon::CT_APPLICATION_JSON);
        request->setBody(updatedValues.toStyledString());

        return runAsyncTest<drogon::HttpResponsePtr>([this, request, id](auto promise) {
                   drogon::app().getLoop()->queueInLoop([this, request, id, promise]() {
                       const auto answer = [promise](const drogon::HttpResponsePtr &resp) {
                           promise->set_value(resp);
                       };
                       if(id)
                           controller.updateItem(request, answer, std::to_string(id));
                       else
                           controller.createItem(request, answer);
                   });
               })
            .get();
    }
};

struct TaxRateCase {
    const char *name;
    Json::Value value;

    // Without it a failure shows the raw bytes of the case.
    friend void PrintTo(const TaxRateCase &taxRate, std::ostream *out) {
        *out << taxRate.name;
    }
};

static std::string taxRateName(const testing::TestParamInfo<TaxRateCase> &info) {
    return info.param.name;
}

// The amounts of an order are multiplied by the tax rate, so a percentage such as 15 is rejected.
class TaxRateRejectedTest : public FinancialDetailsControllerTest, public testing::WithParamInterface<TaxRateCase> {
protected:
    void expectRejected(const int id) {
        const auto resp = writeTaxRate(GetParam().value, id);
        ASSERT_EQ(resp->getStatusCode(), drogon::k400BadRequest);
        EXPECT_EQ((*resp->getJsonObject())["tax_rate"].asString(), "tax_rate must be a number from 0 to 0.3");
    }
};

TEST_P(TaxRateRejectedTest, Create400) {
    expectRejected(0);
}

TEST_P(TaxRateRejectedTest, Update400) {
    expectRejected(1);
}

INSTANTIATE_TEST_SUITE_P(Rates,
                         TaxRateRejectedTest,
                         testing::Values(TaxRateCase{"Percentage", 15},
                                         TaxRateCase{"AboveCap", 0.31},
                                         TaxRateCase{"One", 1},
                                         TaxRateCase{"Negative", -0.01},
                                         TaxRateCase{"PercentageString", "15"},
                                         TaxRateCase{"TrailingText", "0.15abc"},
                                         TaxRateCase{"NotANumber", "nan"}),
                         taxRateName);

class TaxRateAcceptedTest : public FinancialDetailsControllerTest, public testing::WithParamInterface<TaxRateCase> {};

TEST_P(TaxRateAcceptedTest, Create201) {
    EXPECT_EQ(writeTaxRate(GetParam().value)->getStatusCode(), drogon::k201Created);
}

TEST_P(TaxRateAcceptedTest, Update200) {
    EXPECT_EQ(writeTaxRate(GetParam().value, 1)->getStatusCode(), drogon::k200OK);
}

INSTANTIATE_TEST_SUITE_P(Rates,
                         TaxRateAcceptedTest,
                         testing::Values(TaxRateCase{"Zero", 0},
                                         TaxRateCase{"Cap", 0.3},
                                         TaxRateCase{"FractionString", "0.15"}),
                         taxRateName);

TEST_F(FinancialDetailsControllerTest, Create200) {
    testCreate200();
}

TEST_F(FinancialDetailsControllerTest, EmptyBody400) {
    testEmptyBody400();
}

TEST_F(FinancialDetailsControllerTest, RequiredFields400) {
    testRequiredFields400();
}

TEST_F(FinancialDetailsControllerTest, Delete204) {
    testDelete204();
}

TEST_F(FinancialDetailsControllerTest, Update200) {
    testUpdate200();
}

TEST_F(FinancialDetailsControllerTest, GetOne200) {
    testGetOne200();
}

TEST_F(FinancialDetailsControllerTest, GetList200) {
    testGetList200();
}

TEST_F(FinancialDetailsControllerTest, GetOne404) {
    testGetOne404();
}

TEST_F(FinancialDetailsControllerTest, testDeleteItems) {
    testDeleteItems();
}

TEST_F(FinancialDetailsControllerTest, testCreateItems) {
    testCreateItems();
}

TEST_F(FinancialDetailsControllerTest, testUpdateItems) {
    testUpdateItems();
}

TEST_F(AuthorizationTest, FinancialDetailsRejectMissingToken) {
    EXPECT_EQ(send(drogon::Get, "/api/v1/financialdetails", ""), drogon::k401Unauthorized);
}

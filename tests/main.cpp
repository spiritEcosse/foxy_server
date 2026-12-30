#include <gtest/gtest.h>
#include "TestItem.h"
#include "TestUser.h"
#include "TestWorkerThreads.h"
#include "TestPage.h"
#include "TestShippingProfile.h"
#include "TestShippingRate.h"
#include "TestReview.h"
#include "TestBasketItem.h"
#include "TestAddress.h"
#include "TestMedia.h"
#include "TestBasket.h"
#include "TestCountry.h"
#include "TestSocialMedia.h"
#include "TestFinancialDetails.h"
#include "TestOrder.h"
#include "TestPinterestOAuth.h"
#include "TestPin.h"
#include "TestAiAnalyzeImage.h"
#include "TestCollection.h"
#include "TestCollectionItem.h"
#include "TestCors.h"
#include "TestRequestParams.h"
#include "TestSqlEscaping.h"
#include "TestAuthorization.h"
#include "TestOwnership.h"
#include "TestLogin.h"
#include "TestIdsFilter.h"
#include "utils/config.h"
#include "cors.h"

#include <future>
#include <thread>
#include "drogon/drogon_test.h"

struct DbSetupError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

class DrogonTestEnvironment : public ::testing::Environment {
    std::jthread appThread;
    std::atomic<bool> appRunning{false};

public:
    void SetUp() override {
        if(!appRunning.exchange(true)) {
            const auto pgDb = api::v1::getEnv("PG_DB", "foxy_tests");
            const auto pgUser = api::v1::getEnv("PG_USER", "foxy");

            auto runCmd = [](const std::string &cmd) {
                if(std::system(cmd.c_str()) != 0)
                    throw DbSetupError("DB setup command failed: " + cmd);
            };

            runCmd(fmt::format("psql -U {} -d {} -c \"DROP SCHEMA public CASCADE; "
                               "DROP SCHEMA IF EXISTS atlas_schema_revisions CASCADE; "
                               "CREATE SCHEMA public; GRANT ALL ON SCHEMA public TO {};\"",
                               pgUser,
                               pgDb,
                               pgUser));

            runCmd(
                fmt::format("atlas migrate apply --url 'postgres://{}@/{}?host=/var/run/postgresql' --dir 'file://{}'",
                            pgUser,
                            pgDb,
                            TEST_MIGRATIONS_DIR));

            runCmd(fmt::format("psql -U {} -d {} -f '{}'", pgUser, pgDb, TEST_FIXTURES_PATH));

            drogon::app()
                .createDbClient("postgresql", "/var/run/postgresql", 5432, pgDb, pgUser, "", 1, "", "default", true);
            drogon::app().addListener("127.0.0.1", 18080);
            cors::registerCorsMiddleware();

            auto promise = std::make_shared<std::promise<void>>();
            auto future = promise->get_future();

            appThread = std::jthread([promise]() {
                drogon::app().getLoop()->queueInLoop([promise]() {
                    promise->set_value();
                });
                drogon::app().run();
            });

            future.get();
        }
    }

    void TearDown() override {
        if(appRunning.exchange(false)) {
            drogon::app().getLoop()->queueInLoop([]() {
                drogon::app().quit();
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
            });
            appThread.join();
        }
    }
};

::testing::Environment *const env = ::testing::AddGlobalTestEnvironment(new DrogonTestEnvironment());

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

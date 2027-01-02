#include <gtest/gtest.h>
#include "TestItem.h"
#include "TestItemDetails.h"
#include "TestItemSearch.h"
#include "TestPageContent.h"
#include "TestOrderStatus.h"
#include "TestUserAccount.h"
#include "TestDashboard.h"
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
#include "TestFinancialDetails.h"
#include "TestOrder.h"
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
#include "TestConfig.h"
#include "TestFakeAuth.h"
#include "TestSchemaCheck.h"
#include "utils/config.h"
#include "cors.h"

#include <future>
#include <memory>
#include <thread>
#include <libpq-fe.h>
#include "drogon/drogon_test.h"

struct DbSetupError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

namespace {
    // atlas does not use libpq, so it cannot follow libpq's default socket and needs the host spelled out.
    std::string connectedPgHost(const std::string &db, const std::string &user) {
        const std::unique_ptr<PGconn, decltype(&PQfinish)> conn(
            PQconnectdb(fmt::format("dbname={} user={}", db, user).c_str()),
            &PQfinish);
        if(PQstatus(conn.get()) != CONNECTION_OK)
            throw DbSetupError(fmt::format("cannot connect to PostgreSQL: {}", PQerrorMessage(conn.get())));
        return PQhost(conn.get());
    }
}  // namespace

class DrogonTestEnvironment : public ::testing::Environment {
    std::jthread appThread;
    std::atomic<bool> appRunning{false};

public:
    void SetUp() override {
        if(!appRunning.exchange(true)) {
            const auto pgDb = api::v1::getEnv("PG_DB", "foxy_tests");
            // The system user by default: peer authentication on the socket needs no password and no extra role.
            const auto pgUser = api::v1::getEnv("PG_USER", std::getenv("USER"));
            const auto pgHost = api::v1::getPgHost();

            auto runCmd = [](const std::string &cmd) {
                if(std::system(cmd.c_str()) != 0)
                    throw DbSetupError("DB setup command failed: " + cmd);
            };

            // Every worktree has its own database, so the first run has to create it.
            runCmd(fmt::format("psql -U {0} -d postgres -Atc \"SELECT 1 FROM pg_database WHERE datname = '{1}'::name\" "
                               "| grep -q 1 || createdb -U {0} '{1}'",
                               pgUser,
                               pgDb));

            runCmd(fmt::format("psql -U {} -d {} -c \"DROP SCHEMA public CASCADE; "
                               "DROP SCHEMA IF EXISTS atlas_schema_revisions CASCADE; "
                               "CREATE SCHEMA public; GRANT ALL ON SCHEMA public TO {};\"",
                               pgUser,
                               pgDb,
                               pgUser));

            runCmd(fmt::format("atlas migrate apply --url 'postgres://{}@/{}?host={}' --dir 'file://{}'",
                               pgUser,
                               pgDb,
                               connectedPgHost(pgDb, pgUser),
                               TEST_MIGRATIONS_DIR));

            runCmd(fmt::format("psql -U {} -d {} -f '{}'", pgUser, pgDb, TEST_FIXTURES_PATH));

            drogon::app().createDbClient("postgresql", pgHost, 5432, pgDb, pgUser, "", 1, "", "default", true);
            // Port 0: the system picks a free one, see testServerUrl().
            drogon::app().addListener("127.0.0.1", 0);
            cors::registerCorsMiddleware();

            auto promise = std::make_shared<std::promise<void>>();
            auto future = promise->get_future();

            // Runs once the listener is open, so its port is known from here on.
            drogon::app().registerBeginningAdvice([promise]() {
                promise->set_value();
            });
            appThread = std::jthread([]() {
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

// Test runs of different worktrees go on at the same time, so none of them may claim a fixed port.
TEST(TestEnvironmentTest, ServerListensOnAPortChosenByTheSystem) {
    const auto listeners = drogon::app().getListeners();
    ASSERT_EQ(listeners.size(), 1U);
    EXPECT_NE(listeners.front().toPort(), 0);
    EXPECT_NE(listeners.front().toPort(), 18080);
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

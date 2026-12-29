#pragma once

#include "utils/WorkerThreads.h"

#include <future>
#include <gtest/gtest.h>

// A running task must not be joined by the next spawn(): the caller is the event loop.
TEST(WorkerThreadsTest, SpawnKeepsRunningWorkers) {
    std::promise<void> release;
    const auto released = release.get_future().share();
    api::v1::WorkerThreads workers;

    workers.spawn([released]() {
        released.wait();
    });
    workers.spawn([released]() {
        released.wait();
    });

    EXPECT_EQ(workers.size(), 2U);
    release.set_value();
}

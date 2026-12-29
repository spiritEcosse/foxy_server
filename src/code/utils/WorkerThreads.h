#pragma once

#include <atomic>
#include <cstddef>
#include <list>
#include <mutex>
#include <thread>
#include <utility>

namespace api::v1 {
    // Owns the threads that run blocking work off the event loop. Finished threads
    // are released on the next spawn(), so the list is bounded by the number of
    // tasks running at once. Destruction waits for the tasks still running.
    class WorkerThreads {
    public:
        template<typename Task>
        void spawn(Task task) {
            // Built aside and spliced in, so a failed thread start leaves no entry.
            std::list<Worker> started(1);
            Worker &worker = started.front();
            worker.thread = std::jthread([&done = worker.done, task = std::move(task)]() mutable {
                task();
                done = true;
            });

            std::lock_guard lock(mutex_);
            workers_.remove_if([](const Worker &finished) {
                return finished.done.load();
            });
            workers_.splice(workers_.end(), started);
        }

        // Number of threads held, including finished ones not yet released.
        [[nodiscard]] std::size_t size() const {
            std::lock_guard lock(mutex_);
            return workers_.size();
        }

    private:
        struct Worker {
            std::atomic<bool> done{false};
            std::jthread thread;  // declared last: joined before `done` is destroyed
        };

        mutable std::mutex mutex_;
        std::list<Worker> workers_;
    };
}  // namespace api::v1

#pragma once

#include "common.h"
#include <condition_variable>
#include <thread>
#include <mutex>
#include <functional>
#include <stdexcept>

class WorkerPool {
    using Task = std::function<void()>;

    private:
    std::vector<std::jthread> workers;

    std::queue<Task> tasks;

    std::mutex mtx;
    std::condition_variable cv;

    bool stopping = false;

    void worker() {
        while (true) {
            Task task;

            {
                std::unique_lock lock(mtx);

                cv.wait(lock, [this] {
                        return stopping || !tasks.empty();
                        });

                if (stopping && tasks.empty())
                    return;

                task = std::move(tasks.front());
                tasks.pop();
            }

            // Execute without holding the queue mutex.
            task();
        }
    }

    public:
    explicit WorkerPool(size_t numWorkers) {
        if (numWorkers == 0)
            throw std::invalid_argument("WorkerPool needs workers");

        workers.reserve(numWorkers);

        for (size_t i = 0; i < numWorkers; ++i) {
            workers.emplace_back([this] {
                    worker();
                    });
        }
    }

    ~WorkerPool() {
        {
            std::lock_guard lock(mtx);
            stopping = true;
        }

        cv.notify_all();

        // jthread destructors join automatically.
    }

    WorkerPool(const WorkerPool&) = delete;
    WorkerPool& operator=(const WorkerPool&) = delete;

    void enqueue(Task task) {
        {
            std::lock_guard lock(mtx);

            if (stopping)
                throw std::runtime_error("WorkerPool is stopping");

            tasks.push(std::move(task));
        }

        cv.notify_one();
    }
};


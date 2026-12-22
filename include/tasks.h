#pragma once

#include "common.h"
#include <condition_variable>
#include <thread>
#include <mutex>
#include <functional>
#include <stdexcept>

template<typename T>
class TaskQueue {
public:
    void push(T task) {
        {
            std::lock_guard lock(mutex);
            tasks.push(std::move(task));
        }

        condition.notify_one();
    }

    bool pop(T& task) {
        std::unique_lock lock(mutex);

        condition.wait(lock, [this] {
            return closed || !tasks.empty();
        });

        if (tasks.empty())
            return false;

        task = std::move(tasks.front());
        tasks.pop();

        return true;
    }

    void close() {
        {
            std::lock_guard lock(mutex);
            closed = true;
        }

        condition.notify_all();
    }

private:
    std::queue<T> tasks;
    std::mutex mutex;
    std::condition_variable condition;
    bool closed = false;
};


template<typename T>
class ResultQueue {
public:
    void push(T value) {
        std::lock_guard lock(mutex);
        queue.push(std::move(value));
    }

    bool try_pop(T& value) {
        std::lock_guard lock(mutex);

        if (queue.empty())
            return false;

        value = std::move(queue.front());
        queue.pop();

        return true;
    }

private:
    std::queue<T> queue;
    std::mutex mutex;
};

// enum class BrickmapTaskStatus {
//     Waiting, // Waiting for chunk to become available     
//     Generating, // Generating the raw brickmap
//     Ready,
// };

/* struct BrickmapTask {
    glm::ivec3 brickCoord;
    std::shared_future<std::shared_ptr<Chunk>> chunkFuture;
};

struct BrickmapResult {
    glm::ivec3 brickCoord;
    Brickmap brickmap;
};

class BrickmapWorkerPool {
public:
    using Task = BrickmapTask;
    using Result = BrickmapResult;

    explicit BrickmapWorkerPool(size_t numWorkers) {
        workers.reserve(numWorkers);

        for (size_t i = 0; i < numWorkers; ++i) {
            workers.emplace_back([this](std::stop_token) {
                worker_loop();
            });
        }
    }

    ~BrickmapWorkerPool() {
        tasks.close();
        workers.clear(); // jthread destructors join
    }

    void submit(Task task) {
        tasks.push(std::move(task));
    }

    bool try_get_result(Result& result) {
        return results.try_pop(result);
    }

private:
    TaskQueue<Task> tasks;
    ResultQueue<Result> results;

    std::vector<std::jthread> workers;

    void worker_loop() {
        Task task;

        while (tasks.pop(task)) {
            auto result = process(task);
            results.push(std::move(result));
        }
    }

    Result process(const Task& task) {
        // Wait for chunk future
        auto chunk = task.chunkFuture.get();

        // Process brickmap
        auto brickmap = preprocess(chunk->brickGrid[Chunk::BrickGrid::inner(task.brickCoord)]);

        return Result{
            .brickCoord = task.brickCoord,
            .brickmap = brickmap,
        };
    }
}; */

class WorkerPool {
public:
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


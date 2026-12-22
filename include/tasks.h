#include "brickmap.h"
#include "common.h"
#include "world.h"
#include <condition_variable>
#include <thread>
#include <mutex>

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

struct BrickmapTask {
    glm::ivec3 brickCoord;
};

struct BrickmapResult {
    glm::ivec3 brickCoord;
    Brickmap brickmap;
};

class BrickmapWorkerPool {
public:
    using Task = BrickmapTask;
    using Result = BrickmapResult;

    explicit BrickmapWorkerPool(size_t numWorkers, World& world) : world(world) {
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
    World& world;

    std::vector<std::jthread> workers;

    void worker_loop() {
        Task task;

        while (tasks.pop(task)) {
            auto result = process(task);
            results.push(std::move(result));
        }
    }

    Result process(const Task& task) {
        auto chunk = world.chunks.get(Chunk::BrickGrid::upper(task.brickCoord));

        auto brickmap = preprocess(chunk->brickGrid[Chunk::BrickGrid::inner(task.brickCoord)]);

        return Result{
            .brickCoord = task.brickCoord,
            .brickmap = brickmap,
        };
    }
};

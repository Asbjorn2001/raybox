#include <chrono>
#include <iostream>
#include <mutex>
#include <optional>
#include <queue>
#include <thread>

template <typename T>
class Channel {
private:
    std::queue<T> queue;
    std::mutex mtx;
    size_t capacity;
    bool closed = false;

public:
    explicit Channel(size_t capacity) : capacity(capacity) {}

    // Non-blocking send: returns false immediately if closed or full
    bool try_send(T value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (closed || queue.size() >= capacity) {
            return false;
        }
        queue.push(std::move(value));
        return true;
    }

    // Non-blocking receive: returns std::nullopt immediately if empty
    std::optional<T> try_receive() {
        std::lock_guard<std::mutex> lock(mtx);
        if (queue.empty()) {
            return std::nullopt;
        }
        T val = std::move(queue.front());
        queue.pop();
        return val;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mtx);
        closed = true;
    }

    bool is_closed() {
        std::lock_guard<std::mutex> lock(mtx);
        return closed;
    }
};

// Example
/* int main() {
    Channel<int> ch(2); // Capacity of 2

    // Producer
    std::jthread producer([&ch] {
        for (int i = 1; i <= 4; ++i) {
            if (ch.try_send(i)) {
                std::cout << "Sent: " << i << '\n';
            } else {
                std::cout << "Channel full! Dropped: " << i << '\n';
            }
        }
        ch.close();
    });

    // Consumer polling loop
    std::jthread consumer([&ch] {
        while (true) {
            if (auto msg = ch.try_receive()) {
                std::cout << "Received: " << *msg << '\n';
            } else if (ch.is_closed()) {
                break; // Empty and closed
            } else {
                // Prevent 100% CPU spin when empty
                std::this_thread::yield(); 
            }
        }
    });
} */


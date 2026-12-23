#pragma once
#include "safe_queue.hpp"
#include "task.hpp"
#include <vector>
#include <thread>

namespace seatforge {

class ThreadPool {
public:
    explicit ThreadPool(size_t numThreads, size_t queueCapacity);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void submit(Task task);
    void shutdown();
private:
    SafeQueue<Task> queue_;
    std::vector<std::jthread> workers_;
};

}

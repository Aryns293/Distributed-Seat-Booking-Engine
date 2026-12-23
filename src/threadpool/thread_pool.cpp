#include "thread_pool.hpp"
#include <iostream>

namespace seatforge {

ThreadPool::ThreadPool(size_t numThreads, size_t queueCapacity) : queue_(queueCapacity) {
    workers_.reserve(numThreads);
    for (size_t i = 0; i < numThreads; ++i) {
        workers_.emplace_back([this]() {
            while (true) {
                try {
                    Task task = queue_.pop();
                    if (task) {
                        try {
                            task();
                        } catch (const std::exception& e) {
                            std::cerr << "Task threw exception: " << e.what() << "\n";
                        } catch (...) {
                            std::cerr << "Task threw unknown exception\n";
                        }
                    }
                } catch (const std::runtime_error&) {
                    // SafeQueue is shutdown and empty
                    break;
                }
            }
        });
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

void ThreadPool::submit(Task task) {
    queue_.push(std::move(task));
}

void ThreadPool::shutdown() {
    queue_.shutdown();
    workers_.clear(); // std::jthread join on destruction
}

}

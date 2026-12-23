#pragma once
#include <mutex>
#include <condition_variable>
#include <deque>
#include <stdexcept>

template<typename T>
class SafeQueue {
public:
    explicit SafeQueue(size_t maxSize) : maxSize_(maxSize) {
        if (maxSize == 0) throw std::invalid_argument("maxSize must be > 0");
    }

    void push(T item) {
        std::unique_lock<std::mutex> lock(mutex_);
        notFull_.wait(lock, [this] { return items_.size() < maxSize_ || shutdown_; });
        if (shutdown_) {
            throw std::runtime_error("SafeQueue is shutdown");
        }
        items_.push_back(std::move(item));
        notEmpty_.notify_one();
    }

    bool tryPush(T item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (shutdown_ || items_.size() >= maxSize_) {
            return false;
        }
        items_.push_back(std::move(item));
        notEmpty_.notify_one();
        return true;
    }

    T pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        notEmpty_.wait(lock, [this] { return !items_.empty() || shutdown_; });
        if (shutdown_ && items_.empty()) {
            throw std::runtime_error("SafeQueue is shutdown and empty");
        }
        T item = std::move(items_.front());
        items_.pop_front();
        notFull_.notify_one();
        return item;
    }

    bool tryPop(T& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (items_.empty()) {
            return false;
        }
        out = std::move(items_.front());
        items_.pop_front();
        notFull_.notify_one();
        return true;
    }

    void shutdown() {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
        notFull_.notify_all();
        notEmpty_.notify_all();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return items_.size();
    }

private:
    mutable std::mutex mutex_;
    std::condition_variable notFull_;
    std::condition_variable notEmpty_;
    std::deque<T> items_;
    size_t maxSize_;
    bool shutdown_ = false;
};

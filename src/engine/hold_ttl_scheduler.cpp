#include "hold_ttl_scheduler.hpp"

namespace seatforge {

HoldTtlScheduler::HoldTtlScheduler(std::chrono::milliseconds ttl, ThreadPool& pool)
    : ttl_(ttl), pool_(pool) {
    pool_.submit([this]() { this->runLoop(); });
}

HoldTtlScheduler::~HoldTtlScheduler() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
}

void HoldTtlScheduler::scheduleExpiry(uint32_t seatId, uint32_t clientId, uint32_t holdToken, std::function<void()> onExpiry) {
    (void)clientId;
    std::lock_guard<std::mutex> lock(mutex_);
    auto expireAt = std::chrono::steady_clock::now() + ttl_;
    heap_.push({expireAt, seatId, holdToken, std::move(onExpiry), ++nextId_});
    activeHolds_.insert({seatId, holdToken});
    cv_.notify_one();
}

bool HoldTtlScheduler::cancelExpiry(uint32_t seatId, uint32_t holdToken) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = activeHolds_.find({seatId, holdToken});
    if (it != activeHolds_.end()) {
        activeHolds_.erase(it);
        return true;
    }
    return false;
}

void HoldTtlScheduler::runLoop() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_) {
        if (heap_.empty()) {
            cv_.wait(lock);
        } else {
            auto now = std::chrono::steady_clock::now();
            if (now >= heap_.top().expiryTime) {
                auto top = heap_.top();
                heap_.pop();
                auto it = activeHolds_.find({top.seatId, top.holdToken});
                if (it != activeHolds_.end()) {
                    activeHolds_.erase(it);
                    auto cb = std::move(top.onExpiry);
                    lock.unlock();
                    cb();
                    lock.lock();
                }
            } else {
                cv_.wait_until(lock, heap_.top().expiryTime);
            }
        }
    }
}

}

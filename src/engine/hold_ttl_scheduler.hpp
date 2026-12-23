#pragma once
#include "threadpool/thread_pool.hpp"
#include <chrono>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <queue>
#include <cstdint>
#include <unordered_set>

namespace seatforge {

struct TtlEntry {
    std::chrono::steady_clock::time_point expiryTime;
    uint32_t seatId;
    uint32_t holdToken;
    std::function<void()> onExpiry;
    uint64_t id; 

    bool operator>(const TtlEntry& other) const {
        return expiryTime > other.expiryTime;
    }
};

class HoldTtlScheduler {
public:
    explicit HoldTtlScheduler(std::chrono::milliseconds ttl, ThreadPool& pool);
    ~HoldTtlScheduler();

    void scheduleExpiry(uint32_t seatId, uint32_t clientId, uint32_t holdToken, std::function<void()> onExpiry);
    bool cancelExpiry(uint32_t seatId, uint32_t holdToken);

private:
    void runLoop();

    std::chrono::milliseconds ttl_;
    ThreadPool& pool_;
    
    std::priority_queue<TtlEntry, std::vector<TtlEntry>, std::greater<TtlEntry>> heap_;
    
    struct ActiveKey {
        uint32_t seatId;
        uint32_t holdToken;
        bool operator==(const ActiveKey& other) const {
            return seatId == other.seatId && holdToken == other.holdToken;
        }
    };
    struct ActiveKeyHash {
        std::size_t operator()(const ActiveKey& k) const {
            return (static_cast<uint64_t>(k.seatId) << 32) | k.holdToken;
        }
    };
    
    std::unordered_set<ActiveKey, ActiveKeyHash> activeHolds_;
    
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool stop_ = false;
    uint64_t nextId_ = 0;
};

}

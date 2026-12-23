#pragma once
#include "registry/venue_registry.hpp"
#include "hold_ttl_scheduler.hpp"
#include "threadpool/thread_pool.hpp"
#include <string>
#include <chrono>
#include <atomic>

namespace seatforge {

class BookingEngine {
public:
    BookingEngine(VenueRegistry& registry, const std::string& venueName, ThreadPool& pool, std::chrono::milliseconds holdTtl);

    bool holdSeat(uint32_t seatId, uint32_t clientId, uint32_t& outHoldToken);
    bool releaseSeat(uint32_t seatId, uint32_t clientId, uint32_t holdToken);
    bool confirmSeat(uint32_t seatId, uint32_t clientId, uint32_t holdToken);

private:
    VenueRegistry& registry_;
    std::string venueName_;
    HoldTtlScheduler scheduler_;
    std::atomic<uint64_t> sequenceNumber_{1}; 
    
    uint64_t nextSeq() { return sequenceNumber_.fetch_add(1, std::memory_order_relaxed); }
    int64_t nowNanos() const { return std::chrono::steady_clock::now().time_since_epoch().count(); }
};

}

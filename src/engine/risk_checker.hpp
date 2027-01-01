#pragma once
#include "booking_engine.hpp"
#include <chrono>
#include <unordered_map>
#include <mutex>
#include <condition_variable>
#include <cstdint>
#include <list>
#include <set>
#include <utility>
#include <vector>

namespace seatforge {

class RiskChecker {
public:
    enum class RequestOutcome {
        Accepted,
        RejectedInvalidInput,
        RejectedRateLimited,
        RejectedDuplicate, // Reserved/unused; retries return the cached outcome
        RejectedSeatUnavailable
    };

    RiskChecker(BookingEngine& engine, size_t maxSeats, size_t maxTrackedClients, 
                size_t requestsPerWindow, std::chrono::milliseconds windowSize);

    RequestOutcome checkAndHold(uint32_t seatId, uint32_t clientId, 
                                uint64_t requestId, uint32_t& outHoldToken);

private:
    BookingEngine& engine_;
    size_t maxSeats_;
    size_t maxTrackedClients_;
    size_t requestsPerWindow_;
    std::chrono::milliseconds windowSize_;

    struct ClientState {
        struct RequestResult {
            uint64_t requestId;
            uint32_t seatId;
            RequestOutcome outcome;
            uint32_t holdToken;
        };
        std::vector<RequestResult> recentRequests;
        std::vector<std::chrono::steady_clock::time_point> requestTimestamps;
        std::list<uint32_t>::iterator lruIt;
    };

    std::unordered_map<uint32_t, ClientState> clientStates_;
    std::list<uint32_t> lruList_;
    std::set<std::pair<uint32_t, uint64_t>> inFlightRequests_;
    std::condition_variable inFlightCv_;
    std::mutex mutex_;
};

}

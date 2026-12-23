#pragma once
#include "booking_engine.hpp"
#include <chrono>
#include <unordered_map>
#include <mutex>
#include <cstdint>
#include <list>
#include <vector>

namespace seatforge {

class RiskChecker {
public:
    enum class RequestOutcome {
        Accepted,
        RejectedInvalidInput,
        RejectedRateLimited,
        RejectedDuplicate,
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
            RequestOutcome outcome;
            uint32_t holdToken;
        };
        std::vector<RequestResult> recentRequests;
        std::vector<std::chrono::steady_clock::time_point> requestTimestamps;
        std::list<uint32_t>::iterator lruIt;
    };

    std::unordered_map<uint32_t, ClientState> clientStates_;
    std::list<uint32_t> lruList_;
    std::mutex mutex_;
};

}

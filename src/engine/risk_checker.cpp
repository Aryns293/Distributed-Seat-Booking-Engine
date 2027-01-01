#include "risk_checker.hpp"
#include <algorithm>

namespace seatforge {

RiskChecker::RiskChecker(BookingEngine& engine, size_t maxSeats, size_t maxTrackedClients, 
                         size_t requestsPerWindow, std::chrono::milliseconds windowSize)
    : engine_(engine), maxSeats_(maxSeats), maxTrackedClients_(maxTrackedClients), 
      requestsPerWindow_(requestsPerWindow), windowSize_(windowSize) {}

RiskChecker::RequestOutcome RiskChecker::checkAndHold(uint32_t seatId, uint32_t clientId, 
                                                      uint64_t requestId, uint32_t& outHoldToken) {
    if (clientId == 0) return RequestOutcome::RejectedInvalidInput;
    if (seatId >= maxSeats_) return RequestOutcome::RejectedInvalidInput;

    std::unique_lock<std::mutex> lock(mutex_);
    const auto reqKey = std::make_pair(clientId, requestId);

    while (true) {
        auto it = clientStates_.find(clientId);
        if (it != clientStates_.end()) {
            lruList_.splice(lruList_.begin(), lruList_, it->second.lruIt);
            for (const auto& req : it->second.recentRequests) {
                if (req.requestId == requestId) {
                    if (req.seatId != seatId) {
                        return RequestOutcome::RejectedInvalidInput;
                    }
                    outHoldToken = req.holdToken;
                    return req.outcome;
                }
            }
        }
        if (inFlightRequests_.find(reqKey) != inFlightRequests_.end()) {
            inFlightCv_.wait(lock);
            continue;
        }
        break;
    }

    auto now = std::chrono::steady_clock::now();

    auto it = clientStates_.find(clientId);
    if (it == clientStates_.end()) {
        if (clientStates_.size() >= maxTrackedClients_) {
            uint32_t oldestClient = lruList_.back();
            lruList_.pop_back();
            clientStates_.erase(oldestClient);
        }
        lruList_.push_front(clientId);
        ClientState state;
        state.lruIt = lruList_.begin();
        clientStates_[clientId] = state;
        it = clientStates_.find(clientId);
    }

    ClientState& state = it->second;

    auto cutoff = now - windowSize_;
    state.requestTimestamps.erase(
        std::remove_if(state.requestTimestamps.begin(), state.requestTimestamps.end(),
                       [cutoff](const auto& tp) { return tp < cutoff; }),
        state.requestTimestamps.end());

    if (state.requestTimestamps.size() >= requestsPerWindow_) {
        RequestOutcome outcome = RequestOutcome::RejectedRateLimited;
        if (state.recentRequests.size() >= 16) state.recentRequests.erase(state.recentRequests.begin());
        state.recentRequests.push_back({requestId, seatId, outcome, 0});
        return outcome;
    }

    state.requestTimestamps.push_back(now);
    inFlightRequests_.insert(reqKey);
    lock.unlock();

    bool success = false;
    try {
        success = engine_.holdSeat(seatId, clientId, outHoldToken);
    } catch (...) {
        lock.lock();
        inFlightRequests_.erase(reqKey);
        inFlightCv_.notify_all();
        throw;
    }
    RequestOutcome outcome = success ? RequestOutcome::Accepted : RequestOutcome::RejectedSeatUnavailable;

    lock.lock();
    auto it2 = clientStates_.find(clientId);
    if (it2 != clientStates_.end()) {
        if (it2->second.recentRequests.size() >= 16) it2->second.recentRequests.erase(it2->second.recentRequests.begin());
        it2->second.recentRequests.push_back({requestId, seatId, outcome, outHoldToken});
    }
    inFlightRequests_.erase(reqKey);
    inFlightCv_.notify_all();

    return outcome;
}

}

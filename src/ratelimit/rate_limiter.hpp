#pragma once
#include "redis_client.hpp"
#include <chrono>

namespace seatforge {

class DistributedRateLimiter {
public:
    enum class CircuitState { Closed, Open, HalfOpen };

    DistributedRateLimiter(RedisClient& client, size_t capacity, double refillRatePerSecond);

    // Returns true if request allowed, false if denied.
    // If Redis is unreachable, fails open (returns true).
    bool allow(uint32_t clientId);

    CircuitState getCircuitState() const;

private:
    RedisClient& client_;
    double capacity_;
    double refillRate_;
    
    CircuitState circuitState_;
    int consecutiveFailures_;
    std::chrono::steady_clock::time_point lastFailureTime_;
    
    const int maxFailuresBeforeOpen_ = 3;
    const std::chrono::milliseconds cooldownDuration_{5000};
    
    mutable std::mutex mutex_;
};

}

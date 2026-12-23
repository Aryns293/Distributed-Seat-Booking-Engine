#include "rate_limiter.hpp"
#include <iostream>

namespace seatforge {

DistributedRateLimiter::DistributedRateLimiter(RedisClient& client, size_t capacity, double refillRatePerSecond)
    : client_(client), capacity_(capacity), refillRate_(refillRatePerSecond),
      circuitState_(CircuitState::Closed), consecutiveFailures_(0) {}

bool DistributedRateLimiter::allow(uint32_t clientId) {
    std::unique_lock<std::mutex> lock(mutex_);
    auto now = std::chrono::steady_clock::now();
    
    if (circuitState_ == CircuitState::Open) {
        if (now - lastFailureTime_ >= cooldownDuration_) {
            circuitState_ = CircuitState::HalfOpen;
        } else {
            return true; // Fail-open without querying Redis
        }
    }
    
    lock.unlock(); // Release lock for Redis I/O
    
    auto systemNow = std::chrono::system_clock::now();
    double nowSec = std::chrono::duration<double>(systemNow.time_since_epoch()).count();
    std::string key = "rl:client:" + std::to_string(clientId);
    
    auto res = client_.evalCachedScript(key, capacity_, refillRate_, nowSec, 1.0);
    
    lock.lock(); // Reacquire to update state
    if (res.success) {
        if (circuitState_ == CircuitState::HalfOpen || circuitState_ == CircuitState::Closed) {
            circuitState_ = CircuitState::Closed;
            consecutiveFailures_ = 0;
        }
        return res.allowed;
    } else {
        // Genuine failure (network issue, Redis down)
        consecutiveFailures_++;
        lastFailureTime_ = std::chrono::steady_clock::now();
        
        if (circuitState_ == CircuitState::HalfOpen) {
            circuitState_ = CircuitState::Open;
        } else if (circuitState_ == CircuitState::Closed && consecutiveFailures_ >= maxFailuresBeforeOpen_) {
            circuitState_ = CircuitState::Open;
        }
        
        std::cout << "[FAIL-OPEN] Redis unreachable. Bypassing distributed limit for clientId=" << clientId << "\n";
        return true;
    }
}

DistributedRateLimiter::CircuitState DistributedRateLimiter::getCircuitState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return circuitState_;
}

}

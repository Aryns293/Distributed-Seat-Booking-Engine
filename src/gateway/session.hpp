#pragma once
#include <asio.hpp>
#include <memory>
#include "binary_serializer.hpp"
#include "engine/risk_checker.hpp"
#include "engine/booking_engine.hpp"
#include "ratelimit/rate_limiter.hpp"
#include "connection_manager.hpp"

namespace seatforge {

class ConnectionManager;

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(asio::ip::tcp::socket socket, ConnectionManager& manager, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter = nullptr);
    void start();
    void stop();

private:
    void doRead();
    void doWrite();

    asio::ip::tcp::socket socket_;
    ConnectionManager& manager_;
    RiskChecker& riskChecker_;
    BookingEngine& engine_;
    DistributedRateLimiter* rateLimiter_;
    WireMessage readMsg_{};
    WireMessage writeMsg_{};
};

}

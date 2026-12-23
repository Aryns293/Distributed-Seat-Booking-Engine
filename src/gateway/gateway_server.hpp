#pragma once
#include <asio.hpp>
#include "connection_manager.hpp"
#include "engine/risk_checker.hpp"
#include "engine/booking_engine.hpp"
#include "ratelimit/rate_limiter.hpp"

namespace seatforge {

class GatewayServer {
public:
    GatewayServer(asio::io_context& io_context, short port, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter = nullptr);
    void stop();

private:
    void doAccept();

    asio::ip::tcp::acceptor acceptor_;
    ConnectionManager manager_;
    RiskChecker& riskChecker_;
    BookingEngine& engine_;
    DistributedRateLimiter* rateLimiter_;
};

}

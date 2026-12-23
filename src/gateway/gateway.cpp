#include "gateway.hpp"

namespace seatforge {

Gateway::Gateway(short port, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter) {
    server_ = std::make_unique<GatewayServer>(ioContext_, port, riskChecker, engine, rateLimiter);
}

Gateway::~Gateway() {
    stop();
}

void Gateway::start() {
    ioThread_ = std::jthread([this]() {
        ioContext_.run();
    });
}

void Gateway::stop() {
    server_->stop();
    ioContext_.stop();
}

}

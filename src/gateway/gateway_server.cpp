#include "gateway_server.hpp"
#include "session.hpp"

namespace seatforge {

GatewayServer::GatewayServer(asio::io_context& io_context, short port, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter)
    : acceptor_(io_context, asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port)),
      riskChecker_(riskChecker), 
      engine_(engine),
      rateLimiter_(rateLimiter) {
    doAccept();
}

void GatewayServer::stop() {
    acceptor_.close();
    manager_.stopAll();
}

void GatewayServer::doAccept() {
    acceptor_.async_accept(
        [this](asio::error_code ec, asio::ip::tcp::socket socket) {
            if (!acceptor_.is_open()) {
                return;
            }
            if (!ec) {
                auto session = std::make_shared<Session>(std::move(socket), manager_, riskChecker_, engine_, rateLimiter_);
                manager_.join(session);
                session->start();
            }
            doAccept();
        });
}

}

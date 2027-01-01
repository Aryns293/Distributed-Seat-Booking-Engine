#include "session.hpp"
#include <iostream>

namespace seatforge {

Session::Session(asio::ip::tcp::socket socket, ConnectionManager& manager, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter)
    : socket_(std::move(socket)), manager_(manager), riskChecker_(riskChecker), engine_(engine), rateLimiter_(rateLimiter) {
}

void Session::start() {
    doRead();
}

void Session::stop() {
    asio::error_code ec;
    socket_.close(ec);
}

void Session::doRead() {
    auto self(shared_from_this());
    asio::async_read(socket_, asio::buffer(&readMsg_, sizeof(WireMessage)),
        [this, self](asio::error_code ec, std::size_t /*length*/) {
            if (!ec) {
                writeMsg_ = WireMessage{};
                writeMsg_.type = MessageType::Response;
                writeMsg_.payload.response.requestId = 0;
                writeMsg_.payload.response.holdToken = 0;
                
                if (readMsg_.type == MessageType::HoldRequest) {
                    writeMsg_.payload.response.requestId = readMsg_.payload.hold.requestId;
                    uint32_t token = 0;
                    
                    bool allowed = true;
                    if (rateLimiter_) {
                        allowed = rateLimiter_->allow(readMsg_.payload.hold.clientId);
                    }
                    
                    if (!allowed) {
                        writeMsg_.payload.response.outcome = 2; // RateLimited
                        writeMsg_.payload.response.holdToken = 0;
                    } else {
                        auto outcome = riskChecker_.checkAndHold(
                            readMsg_.payload.hold.seatId,
                            readMsg_.payload.hold.clientId,
                            readMsg_.payload.hold.requestId,
                            token
                        );
                        writeMsg_.payload.response.outcome = static_cast<uint8_t>(outcome);
                        writeMsg_.payload.response.holdToken = token;
                    }
                } else if (readMsg_.type == MessageType::ReleaseRequest) {
                    bool ok = engine_.releaseSeat(
                        readMsg_.payload.release.seatId,
                        readMsg_.payload.release.clientId,
                        readMsg_.payload.release.holdToken
                    );
                    writeMsg_.payload.response.outcome = ok ? 0 : 4;
                } else if (readMsg_.type == MessageType::ConfirmRequest) {
                    bool ok = engine_.confirmSeat(
                        readMsg_.payload.confirm.seatId,
                        readMsg_.payload.confirm.clientId,
                        readMsg_.payload.confirm.holdToken
                    );
                    writeMsg_.payload.response.outcome = ok ? 0 : 4;
                } else {
                    writeMsg_.payload.response.outcome = 1;
                }
                
                doWrite();
            } else {
                manager_.leave(self);
            }
        });
}

void Session::doWrite() {
    auto self(shared_from_this());
    asio::async_write(socket_, asio::buffer(&writeMsg_, sizeof(WireMessage)),
        [this, self](asio::error_code ec, std::size_t /*length*/) {
            if (!ec) {
                doRead();
            } else {
                manager_.leave(self);
            }
        });
}

}

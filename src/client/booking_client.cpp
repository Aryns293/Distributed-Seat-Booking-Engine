#include "booking_client.hpp"
#include <iostream>

namespace seatforge {

BookingClient::BookingClient(const std::string& host, short port)
    : socket_(ioContext_), host_(host), port_(port) {}

bool BookingClient::connect() {
    asio::error_code ec;
    asio::ip::tcp::resolver resolver(ioContext_);
    auto endpoints = resolver.resolve(host_, std::to_string(port_), ec);
    if (ec) return false;
    asio::connect(socket_, endpoints, ec);
    return !ec;
}

void BookingClient::disconnect() {
    asio::error_code ec;
    socket_.close(ec);
}

WireMessage BookingClient::sendRequest(const WireMessage& req) {
    WireMessage resp{};
    resp.type = MessageType::Response;
    resp.payload.response.outcome = 99; // Default unknown error
    
    asio::error_code ec;
    asio::write(socket_, asio::buffer(&req, sizeof(WireMessage)), ec);
    if (ec) return resp;
    
    WireMessage tmp{};
    asio::read(socket_, asio::buffer(&tmp, sizeof(WireMessage)), ec);
    if (ec || tmp.type != MessageType::Response) return resp;
    return tmp;
}

}

#ifndef STRESS_RUNNER_LINK
int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "Usage: booking_client <host> <port> <action> [seatId] [clientId] [holdToken|requestId]\n";
        std::cerr << "Actions: hold, release, confirm\n";
        return 1;
    }
    
    std::string host = argv[1];
    short port = std::stoi(argv[2]);
    std::string action = argv[3];
    
    seatforge::BookingClient client(host, port);
    if (!client.connect()) {
        std::cerr << "Failed to connect to " << host << ":" << port << "\n";
        return 1;
    }
    
    seatforge::WireMessage req{};
    
    if (action == "hold" && argc >= 6) {
        req.type = seatforge::MessageType::HoldRequest;
        req.payload.hold.seatId = std::stoi(argv[4]);
        req.payload.hold.clientId = std::stoi(argv[5]);
        req.payload.hold.requestId = (argc >= 7)
            ? std::stoull(argv[6])
            : static_cast<uint64_t>(1000 + req.payload.hold.clientId); // Default mock
    } else if (action == "release" && argc >= 7) {
        req.type = seatforge::MessageType::ReleaseRequest;
        req.payload.release.seatId = std::stoi(argv[4]);
        req.payload.release.clientId = std::stoi(argv[5]);
        req.payload.release.holdToken = std::stoi(argv[6]);
    } else if (action == "confirm" && argc >= 7) {
        req.type = seatforge::MessageType::ConfirmRequest;
        req.payload.confirm.seatId = std::stoi(argv[4]);
        req.payload.confirm.clientId = std::stoi(argv[5]);
        req.payload.confirm.holdToken = std::stoi(argv[6]);
    } else {
        std::cerr << "Invalid arguments for action " << action << "\n";
        return 1;
    }
    
    seatforge::WireMessage resp = client.sendRequest(req);
    
    auto outcomeStr = [](uint8_t code) {
        switch(code) {
            case 0: return "Accepted (Success)";
            case 1: return "RejectedInvalidInput";
            case 2: return "RejectedRateLimited";
            case 3: return "RejectedDuplicate"; // Reserved/unused; RiskChecker replays cached outcome
            case 4: return "RejectedSeatUnavailable";
            default: return "UnknownError";
        }
    };
    
    std::cout << "[Client] Action: " << action << "\n";
    std::cout << "Outcome: " << outcomeStr(resp.payload.response.outcome) << "\n";
    std::cout << "Token: " << resp.payload.response.holdToken << "\n";
    
    client.disconnect();
    return 0;
}
#endif

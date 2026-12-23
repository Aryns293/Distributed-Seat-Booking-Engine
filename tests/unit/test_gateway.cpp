#include <asio.hpp>
#include "gateway/gateway.hpp"
#include "gateway/binary_serializer.hpp"
#include <iostream>
#include <vector>
#include <thread>
#include <latch>

using namespace seatforge;
int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_real_socket_basic() {
    { Wal temp("gateway_wal.bin"); temp.reset(); }
    ThreadPool pool(2, 100);
    VenueRegistry reg;
    reg.createVenue("GateVenue", 10, "gateway_wal.bin");
    BookingEngine engine(reg, "GateVenue", pool, std::chrono::seconds(30));
    RiskChecker checker(engine, 10, 10, 10, std::chrono::seconds(1));
    Gateway gw(9999, checker, engine);
    gw.start();
    
    asio::io_context io;
    asio::ip::tcp::socket sock(io);
    sock.connect(asio::ip::tcp::endpoint(asio::ip::address::from_string("127.0.0.1"), 9999));
    
    WireMessage req;
    req.type = MessageType::HoldRequest;
    req.payload.hold.seatId = 1;
    req.payload.hold.clientId = 5;
    req.payload.hold.requestId = 1001;
    
    asio::write(sock, asio::buffer(&req, sizeof(WireMessage)));
    
    WireMessage resp;
    asio::read(sock, asio::buffer(&resp, sizeof(WireMessage)));
    
    auto outcomeStr = [](uint8_t code) {
        switch(code) {
            case 0: return "Accepted (Success)";
            case 1: return "RejectedInvalidInput";
            case 2: return "RejectedRateLimited";
            case 3: return "RejectedDuplicate";
            case 4: return "RejectedSeatUnavailable";
            default: return "Unknown";
        }
    };
    std::cout << "  Response outcome: " << outcomeStr(resp.payload.response.outcome) << "\n";
    std::cout << "  Response hold token: " << resp.payload.response.holdToken << "\n";
    
    gw.stop();
    return resp.payload.response.outcome == 0;
}

bool test_real_socket_contention() {
    { Wal temp("gateway_race_wal.bin"); temp.reset(); }
    ThreadPool pool(4, 1000);
    VenueRegistry reg;
    reg.createVenue("RaceVenue", 10, "gateway_race_wal.bin");
    BookingEngine engine(reg, "RaceVenue", pool, std::chrono::seconds(30));
    RiskChecker checker(engine, 10, 200, 200, std::chrono::seconds(10));
    Gateway gw(9998, checker, engine);
    gw.start();
    
    std::latch startLatch(100);
    std::atomic<int> successCount{0};
    
    std::vector<std::jthread> clients;
    for (int i = 0; i < 100; ++i) {
        clients.emplace_back([&, i]() {
            asio::io_context io;
            asio::ip::tcp::socket sock(io);
            sock.connect(asio::ip::tcp::endpoint(asio::ip::address::from_string("127.0.0.1"), 9998));
            
            WireMessage req;
            req.type = MessageType::HoldRequest;
            req.payload.hold.seatId = 5;
            req.payload.hold.clientId = 10 + i;
            req.payload.hold.requestId = 2000 + i;
            
            startLatch.count_down();
            startLatch.wait();
            
            asio::write(sock, asio::buffer(&req, sizeof(WireMessage)));
            WireMessage resp;
            asio::read(sock, asio::buffer(&resp, sizeof(WireMessage)));
            
            if (resp.payload.response.outcome == 0) {
                successCount++;
            }
        });
    }
    
    for (auto& t : clients) t.join();
    
    gw.stop();
    size_t walCount = reg.getWal("RaceVenue").readAll().size();
    std::cout << "  Successful holds: " << successCount.load() << " | WAL entries: " << walCount << "\n";
    return successCount.load() == 1 && walCount == 1;
}

bool run_contention_multiple() {
    std::cout << "Running 10x real-socket contention tests...\n";
    int passCount = 0;
    for (int i = 0; i < 10; ++i) {
        if (test_real_socket_contention()) passCount++;
    }
    std::cout << "Passed " << passCount << "/10 socket contention runs.\n";
    return passCount == 10;
}

bool test_disconnect_handling() {
    { Wal temp("gateway_disc_wal.bin"); temp.reset(); }
    ThreadPool pool(2, 100);
    VenueRegistry reg;
    reg.createVenue("DiscVenue", 10, "gateway_disc_wal.bin");
    BookingEngine engine(reg, "DiscVenue", pool, std::chrono::seconds(30));
    RiskChecker checker(engine, 10, 10, 10, std::chrono::seconds(1));
    Gateway gw(9997, checker, engine);
    gw.start();
    
    std::cout << "  [Action] Client 1 connecting, sending partial request (header only), and abruptly closing socket.\n";
    {
        asio::io_context io;
        asio::ip::tcp::socket sock(io);
        sock.connect(asio::ip::tcp::endpoint(asio::ip::address::from_string("127.0.0.1"), 9997));
        WireMessage req;
        req.type = MessageType::HoldRequest;
        asio::write(sock, asio::buffer(&req, 1)); // Write only 1 byte
        sock.close();
    }
    
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    
    std::cout << "  [Action] Server is still running. Client 2 now connects to send a legitimate request.\n";
    asio::io_context io;
    asio::ip::tcp::socket sock(io);
    sock.connect(asio::ip::tcp::endpoint(asio::ip::address::from_string("127.0.0.1"), 9997));
    
    WireMessage req;
    req.type = MessageType::HoldRequest;
    req.payload.hold.seatId = 1;
    req.payload.hold.clientId = 5;
    req.payload.hold.requestId = 1001;
    
    asio::write(sock, asio::buffer(&req, sizeof(WireMessage)));
    WireMessage resp;
    asio::read(sock, asio::buffer(&resp, sizeof(WireMessage)));
    
    auto outcomeStr = [](uint8_t code) {
        switch(code) {
            case 0: return "Accepted (Success)";
            case 1: return "RejectedInvalidInput";
            case 2: return "RejectedRateLimited";
            case 3: return "RejectedDuplicate";
            case 4: return "RejectedSeatUnavailable";
            default: return "Unknown";
        }
    };
    std::cout << "  [Result] Client 2 response outcome: " << outcomeStr(resp.payload.response.outcome) << "\n";
    
    gw.stop();
    return resp.payload.response.outcome == 0;
}

int main() {
    runTest("Gateway test_real_socket_basic", test_real_socket_basic);
    runTest("Gateway run_contention_multiple", run_contention_multiple);
    runTest("Gateway test_disconnect_handling", test_disconnect_handling);
    return failCount == 0 ? 0 : 1;
}

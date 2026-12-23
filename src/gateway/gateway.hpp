#pragma once
#include "engine/risk_checker.hpp"
#include "engine/booking_engine.hpp"
#include "gateway_server.hpp"
#include <asio.hpp>
#include <thread>
#include <memory>

namespace seatforge {

class Gateway {
public:
    // We choose to use a SEPARATE thread for the io_context rather than the shared ThreadPool.
    // Reasoning: The ThreadPool is optimized for compute-bound, blocking tasks (e.g. TTL expiry logic, 
    // WAL I/O if we ever offload it, or CPU-heavy risk checks). The asio io_context is heavily 
    // optimized for non-blocking asynchronous event loops. Mixing them can lead to head-of-line 
    // blocking where a slow ThreadPool task delays socket reads/writes, ruining latency. By using 
    // a dedicated single I/O thread (since our requests are tiny and fast), we maximize socket responsiveness.
    Gateway(short port, RiskChecker& riskChecker, BookingEngine& engine, DistributedRateLimiter* rateLimiter = nullptr);
    ~Gateway();

    void start();
    void stop();

private:
    asio::io_context ioContext_;
    std::unique_ptr<GatewayServer> server_;
    std::jthread ioThread_;
};

}

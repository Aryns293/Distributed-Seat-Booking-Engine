#include "gateway/gateway.hpp"
#include "engine/booking_engine.hpp"
#include "engine/risk_checker.hpp"
#include "registry/venue_registry.hpp"
#include "threadpool/thread_pool.hpp"
#include "ratelimit/redis_client.hpp"
#include "ratelimit/rate_limiter.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <fstream>
#include <sstream>
#include <csignal>

using namespace seatforge;

std::string loadScriptFile(const std::string& path) {
    std::ifstream t(path);
    if (!t.is_open()) return "";
    std::stringstream buffer;
    buffer << t.rdbuf();
    return buffer.str();
}

Gateway* g_gateway = nullptr;

void signalHandler(int signum) {
    std::cout << "\nInterrupt signal (" << signum << ") received. Shutting down...\n";
    if (g_gateway) {
        g_gateway->stop();
    }
    exit(signum);
}

int main() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    std::cout << "=== Starting SeatForge Demo Server ===\n";
    
    // 1. Thread Pool
    ThreadPool pool(4, 1000);
    
    // 2. Venue Registry & Engine
    VenueRegistry reg;
    reg.createVenue("DemoVenue", 2000, "demo_wal.bin");
    BookingEngine engine(reg, "DemoVenue", pool, std::chrono::seconds(30));
    
    // 3. Risk Checker (allow 100 reqs/sec locally per client, maxSeatId=2000)
    RiskChecker checker(engine, 2000, 1000, 100, std::chrono::seconds(1));
    
    // 4. Redis Client & Distributed Rate Limiter
    RedisClient redisClient("127.0.0.1", 6379);
    redisClient.connect(); // Note: if it fails, it will gracefully fail-open later
    std::string lua = loadScriptFile("scripts/redis/token_bucket.lua");
    if (!lua.empty()) {
        redisClient.loadScript(lua);
    } else {
        std::cerr << "Warning: Could not load token_bucket.lua. Redis limiter might fail.\n";
    }
    DistributedRateLimiter rateLimiter(redisClient, 50, 50.0); // 50 reqs/sec global capacity
    
    // 5. Gateway
    Gateway gateway(8080, checker, engine, &rateLimiter);
    g_gateway = &gateway;
    
    std::cout << "Server running on port 8080. Press Ctrl+C to stop.\n";
    gateway.start();
    
    // Block forever until signal
    while (true) {
        std::this_thread::sleep_for(std::chrono::hours(1));
    }
    
    return 0;
}

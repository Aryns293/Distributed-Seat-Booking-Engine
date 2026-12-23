#include "stress_runner.hpp"
#include "booking_client.hpp"
#include <iostream>
#include <vector>
#include <thread>
#include <chrono>
#include <latch>
#include <atomic>
#include <algorithm>
#include <unordered_set>
#include <mutex>

namespace seatforge {

StressRunner::StressRunner(const std::string& host, short port) : host_(host), port_(port) {}

void StressRunner::runThroughput(int threadCount, int durationSeconds) {
    std::cout << "Starting Throughput Test: " << threadCount << " threads for " << durationSeconds << "s\n";
    std::latch startLatch(threadCount);
    std::atomic<bool> running(true);
    std::atomic<uint64_t> totalRequests(0);
    
    std::atomic<uint64_t> totalAccepted(0);
    std::atomic<uint64_t> totalRateLimited(0);
    std::atomic<uint64_t> totalUnavailable(0);
    std::atomic<uint64_t> totalOther(0);
    
    std::mutex distinctSeatsMutex;
    std::unordered_set<uint32_t> allDistinctAcceptedSeats;
    
    std::vector<std::jthread> workers;
    for (int i = 0; i < threadCount; ++i) {
        workers.emplace_back([&, i]() {
            BookingClient client(host_, port_);
            if (!client.connect()) {
                std::cerr << "Thread " << i << " failed to connect\n";
                startLatch.count_down();
                return;
            }
            
            WireMessage req;
            req.type = MessageType::HoldRequest;
            req.payload.hold.requestId = 0;
            
            startLatch.count_down();
            startLatch.wait();
            
            uint64_t localReq = 0;
            uint64_t localAccepted = 0;
            uint64_t localRateLimited = 0;
            uint64_t localUnavailable = 0;
            uint64_t localOther = 0;
            std::unordered_set<uint32_t> localDistinctAccepted;
            
            while (running.load(std::memory_order_relaxed)) {
                // Rotate clientIds across a large pool (10,000) to measure real engine capacity 
                // without getting immediately blocked by the per-client token bucket limits
                req.payload.hold.clientId = 5000 + (localReq % 10000);
                req.payload.hold.seatId = localReq % 1000; // Spread across 1000 seats
                req.payload.hold.requestId = ++localReq;
                
                WireMessage resp = client.sendRequest(req);
                if (resp.payload.response.outcome == 0) {
                    localAccepted++;
                    localDistinctAccepted.insert(req.payload.hold.seatId);
                } else if (resp.payload.response.outcome == 2) {
                    localRateLimited++;
                } else if (resp.payload.response.outcome == 4) {
                    localUnavailable++;
                } else {
                    localOther++;
                }
            }
            
            totalRequests.fetch_add(localReq, std::memory_order_relaxed);
            totalAccepted.fetch_add(localAccepted, std::memory_order_relaxed);
            totalRateLimited.fetch_add(localRateLimited, std::memory_order_relaxed);
            totalUnavailable.fetch_add(localUnavailable, std::memory_order_relaxed);
            totalOther.fetch_add(localOther, std::memory_order_relaxed);
            
            {
                std::lock_guard<std::mutex> lock(distinctSeatsMutex);
                for (uint32_t s : localDistinctAccepted) {
                    allDistinctAcceptedSeats.insert(s);
                }
            }
            
            client.disconnect();
        });
    }
    
    startLatch.wait();
    auto start = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::seconds(durationSeconds));
    running.store(false, std::memory_order_relaxed);
    
    for (auto& t : workers) t.join();
    auto end = std::chrono::steady_clock::now();
    std::chrono::duration<double> elapsed = end - start;
    
    double reqSec = totalRequests.load() / elapsed.count();
    std::cout << "--- Throughput Results ---\n";
    std::cout << "Build: Release\n";
    std::cout << "Elapsed: " << elapsed.count() << "s\n";
    std::cout << "Total Requests Attempted: " << totalRequests.load() << "\n";
    std::cout << "  -> Accepted: " << totalAccepted.load() << "\n";
    std::cout << "     (Configured demo venue capacity hammered: 1000 seats)\n";
    std::cout << "     (Distinct seatIds actually acquired: " << allDistinctAcceptedSeats.size() << " seats)\n";
    std::cout << "  -> Rejected (Rate Limited): " << totalRateLimited.load() << "\n";
    std::cout << "  -> Rejected (Seat Unavailable): " << totalUnavailable.load() << "\n";
    std::cout << "  -> Rejected (Other): " << totalOther.load() << "\n";
    std::cout << "Raw Request-Handling Throughput: " << reqSec << " requests/sec (Includes limit rejections)\n";
}

void StressRunner::runLatency(int requestCount) {
    std::cout << "Starting Latency Test: " << requestCount << " single-connection ops\n";
    BookingClient client(host_, port_);
    if (!client.connect()) {
        std::cerr << "Failed to connect for latency test\n";
        return;
    }
    
    std::vector<double> latencies;
    latencies.reserve(requestCount);
    
    WireMessage req;
    req.type = MessageType::HoldRequest;
    req.payload.hold.seatId = 1;
    req.payload.hold.clientId = 6000;
    
    for (int i = 0; i < requestCount; ++i) {
        req.payload.hold.requestId = i;
        auto start = std::chrono::steady_clock::now();
        client.sendRequest(req);
        auto end = std::chrono::steady_clock::now();
        
        std::chrono::duration<double, std::nano> ns = end - start;
        latencies.push_back(ns.count());
    }
    
    client.disconnect();
    
    std::sort(latencies.begin(), latencies.end());
    double p50 = latencies[requestCount * 0.50];
    double p90 = latencies[requestCount * 0.90];
    double p99 = latencies[requestCount * 0.99];
    
    std::cout << "--- Latency Results ---\n";
    std::cout << "Build: Release\n";
    std::cout << "Count: " << requestCount << " single-ops\n";
    std::cout << "p50: " << p50 << " ns\n";
    std::cout << "p90: " << p90 << " ns\n";
    std::cout << "p99: " << p99 << " ns\n";
}

}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cerr << "Usage: stress_runner <host> <port> <mode: throughput|latency> [args...]\n";
        return 1;
    }
    
    std::string host = argv[1];
    short port = std::stoi(argv[2]);
    std::string mode = argv[3];
    
    seatforge::StressRunner runner(host, port);
    
    if (mode == "throughput" && argc >= 6) {
        int threads = std::stoi(argv[4]);
        int duration = std::stoi(argv[5]);
        runner.runThroughput(threads, duration);
    } else if (mode == "latency" && argc >= 5) {
        int count = std::stoi(argv[4]);
        runner.runLatency(count);
    } else {
        std::cerr << "Invalid arguments.\n";
        return 1;
    }
    
    return 0;
}

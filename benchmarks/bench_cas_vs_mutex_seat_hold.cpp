#include "engine/seat_map.hpp"
#include "engine/seat_map_locking.hpp"
#include <iostream>
#include <vector>
#include <thread>
#include <latch>
#include <chrono>
#include <algorithm>

using namespace seatforge;

#ifdef NDEBUG
const bool is_release = true;
#else
const bool is_release = false;
#endif

void print_percentiles(const std::string& name, std::vector<double>& latencies) {
    if (latencies.empty()) return;
    std::sort(latencies.begin(), latencies.end());
    size_t n = latencies.size();
    double p50 = latencies[n * 50 / 100];
    double p90 = latencies[n * 90 / 100];
    double p99 = latencies[n * 99 / 100];
    double p999 = latencies[n * 999 / 1000];
    std::cout << name << " Latencies (ns) - p50: " << p50 
              << ", p90: " << p90 
              << ", p99: " << p99 
              << ", p99.9: " << p999 << "\n";
}

template<typename MapType>
void bench_uncontended(const std::string& name) {
    const int ITERS = 100000;
    MapType map(1);
    std::vector<double> latencies;
    latencies.reserve(ITERS);
    
    for (int i = 1; i <= ITERS; ++i) {
        uint32_t token = 0;
        auto start = std::chrono::high_resolution_clock::now();
        map.tryHold(0, i, token);
        map.release(0, i, token);
        auto end = std::chrono::high_resolution_clock::now();
        
        latencies.push_back(std::chrono::duration<double, std::nano>(end - start).count());
    }
    
    print_percentiles(name + " Uncontended (hold+release pair)", latencies);
}

template<typename MapType>
void bench_contended(const std::string& name) {
    const int NUM_THREADS = 100;
    const int ITERS_PER_THREAD = 1000;
    MapType map(1);
    std::vector<double> all_latencies;
    
    std::latch start_latch(1);
    std::latch done_latch(NUM_THREADS);
    std::vector<std::jthread> threads;
    std::vector<std::vector<double>> thread_latencies(NUM_THREADS);
    
    for (int t = 0; t < NUM_THREADS; ++t) {
        thread_latencies[t].reserve(ITERS_PER_THREAD);
        threads.emplace_back([&, t]() {
            start_latch.wait();
            for (int i = 1; i <= ITERS_PER_THREAD; ++i) {
                uint32_t clientId = (t * ITERS_PER_THREAD) + i;
                uint32_t token = 0;
                
                auto start = std::chrono::high_resolution_clock::now();
                bool success = map.tryHold(0, clientId, token);
                if (success) {
                    map.release(0, clientId, token);
                }
                auto end = std::chrono::high_resolution_clock::now();
                
                thread_latencies[t].push_back(std::chrono::duration<double, std::nano>(end - start).count());
            }
            done_latch.count_down();
        });
    }
    
    start_latch.count_down();
    done_latch.wait();
    
    for (int t = 0; t < NUM_THREADS; ++t) {
        all_latencies.insert(all_latencies.end(), thread_latencies[t].begin(), thread_latencies[t].end());
    }
    
    print_percentiles(name + " Contended (latency across winner + all losers)", all_latencies);
}

int main() {
    if (!is_release) {
        std::cout << "WARNING: This is a Debug build! Performance numbers are meaningless.\n";
        return 1;
    }
    std::cout << "Build: Release\n";
    
    bench_uncontended<SeatMap>("SeatMap");
    bench_uncontended<SeatMapLocking>("SeatMapLocking");
    
    bench_contended<SeatMap>("SeatMap");
    bench_contended<SeatMapLocking>("SeatMapLocking");
    
    return 0;
}

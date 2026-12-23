#include "engine/seat_map.hpp"
#include "engine/seat_map_locking.hpp"
#include <iostream>
#include <string>
#include <thread>
#include <latch>
#include <vector>
#include <atomic>

using namespace seatforge;

int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "Running " << name << "... ";
    if (testFn()) {
        std::cout << "[PASS]\n";
    } else {
        std::cout << "[FAIL]\n";
        failCount++;
    }
}

template<typename MapType>
bool test_fresh_seat_is_free() {
    MapType map(10);
    return map.getStatus(5) == SeatStatus::Free;
}

template<typename MapType>
bool test_tryHold_success() {
    MapType map(10);
    uint32_t token = 0;
    if (!map.tryHold(5, 42, token)) return false;
    return map.getStatus(5) == SeatStatus::Held;
}

template<typename MapType>
bool test_tryHold_already_held() {
    MapType map(10);
    uint32_t token1 = 0;
    uint32_t token2 = 0;
    map.tryHold(5, 42, token1);
    return map.tryHold(5, 43, token2) == false;
}

template<typename MapType>
bool test_release_success() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    if (!map.release(5, 42, token)) return false;
    return map.getStatus(5) == SeatStatus::Free;
}

template<typename MapType>
bool test_release_wrong_token() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    if (map.release(5, 42, token + 1)) return false;
    return map.getStatus(5) == SeatStatus::Held;
}

template<typename MapType>
bool test_release_wrong_client() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    if (map.release(5, 43, token)) return false;
    return map.getStatus(5) == SeatStatus::Held;
}

template<typename MapType>
bool test_confirm_success() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    if (!map.confirm(5, 42, token)) return false;
    return map.getStatus(5) == SeatStatus::Booked;
}

template<typename MapType>
bool test_confirm_already_booked() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    map.confirm(5, 42, token);
    return map.confirm(5, 42, token) == false;
}

template<typename MapType>
bool test_release_on_booked() {
    MapType map(10);
    uint32_t token = 0;
    map.tryHold(5, 42, token);
    map.confirm(5, 42, token);
    return map.release(5, 42, token) == false;
}

template<typename MapType>
bool test_tryHold_on_booked() {
    MapType map(10);
    uint32_t token1 = 0, token2 = 0;
    map.tryHold(5, 42, token1);
    map.confirm(5, 42, token1);
    return map.tryHold(5, 43, token2) == false;
}

template<typename MapType>
bool test_out_of_range() {
    MapType map(10);
    uint32_t token = 0;
    if (map.tryHold(10, 42, token)) return false;
    if (map.release(10, 42, token)) return false;
    if (map.confirm(10, 42, token)) return false;
    if (map.getStatus(10) != SeatStatus::Invalid) return false;
    return true;
}

template<typename MapType>
bool run_stress_test_iteration() {
    MapType map(1);
    std::latch start_latch(1);
    std::atomic<int> successCount{0};
    std::vector<std::jthread> threads;
    
    for (int i = 1; i <= 100; ++i) {
        threads.emplace_back([&, i]() {
            start_latch.wait();
            uint32_t token = 0;
            if (map.tryHold(0, i, token)) {
                successCount++;
            }
        });
    }
    
    start_latch.count_down();
    threads.clear(); // joins all jthreads
    
    if (successCount != 1) return false;
    return map.getStatus(0) == SeatStatus::Held;
}

template<typename MapType>
void run_all_tests(const std::string& prefix) {
    runTest(prefix + " fresh_seat_is_free", test_fresh_seat_is_free<MapType>);
    runTest(prefix + " tryHold_success", test_tryHold_success<MapType>);
    runTest(prefix + " tryHold_already_held", test_tryHold_already_held<MapType>);
    runTest(prefix + " release_success", test_release_success<MapType>);
    runTest(prefix + " release_wrong_token", test_release_wrong_token<MapType>);
    runTest(prefix + " release_wrong_client", test_release_wrong_client<MapType>);
    runTest(prefix + " confirm_success", test_confirm_success<MapType>);
    runTest(prefix + " confirm_already_booked", test_confirm_already_booked<MapType>);
    runTest(prefix + " release_on_booked", test_release_on_booked<MapType>);
    runTest(prefix + " tryHold_on_booked", test_tryHold_on_booked<MapType>);
    runTest(prefix + " out_of_range", test_out_of_range<MapType>);
    
    int stressPasses = 0;
    for (int i = 0; i < 20; ++i) {
        std::cout << "Running " << prefix << " stress_test iteration " << i + 1 << "... ";
        if (run_stress_test_iteration<MapType>()) {
            std::cout << "[PASS]\n";
            stressPasses++;
        } else {
            std::cout << "[FAIL]\n";
            failCount++;
        }
    }
    std::cout << prefix << " stress test: " << stressPasses << "/20 iterations passed\n";
}

int main() {
    run_all_tests<SeatMap>("SeatMap");
    run_all_tests<SeatMapLocking>("SeatMapLocking");
    
    if (failCount > 0) {
        std::cout << failCount << " tests failed!\n";
        return 1;
    }
    std::cout << "All tests passed!\n";
    return 0;
}

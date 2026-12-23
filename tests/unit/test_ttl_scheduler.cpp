#include "engine/hold_ttl_scheduler.hpp"
#include "threadpool/thread_pool.hpp"
#include <iostream>
#include <chrono>
#include <thread>
#include <atomic>
#include <string>

using namespace seatforge;
int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_schedule_and_fire() {
    ThreadPool pool(2, 100);
    HoldTtlScheduler sched(std::chrono::milliseconds(200), pool);
    
    std::atomic<bool> fired{false};
    auto start = std::chrono::steady_clock::now();
    sched.scheduleExpiry(1, 100, 1, [&]() {
        fired = true;
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    auto end = std::chrono::steady_clock::now();
    auto dur = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    std::cout << "Measured elapsed time: " << dur << "ms\n";
    std::cout << "Fired: " << (fired ? "true" : "false") << "\n";
    return fired.load() == true;
}

bool test_schedule_and_cancel() {
    ThreadPool pool(2, 100);
    HoldTtlScheduler sched(std::chrono::milliseconds(200), pool);
    
    std::atomic<bool> fired{false};
    sched.scheduleExpiry(2, 101, 2, [&]() {
        fired = true;
    });
    
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    bool cancelled = sched.cancelExpiry(2, 2);
    std::cout << "Cancelled successfully: " << (cancelled ? "true" : "false") << "\n";
    
    std::this_thread::sleep_for(std::chrono::milliseconds(250)); // wait past original TTL
    std::cout << "Fired after cancel: " << (fired ? "true" : "false") << "\n";
    
    return cancelled && !fired.load();
}

int main() {
    runTest("TtlScheduler test_schedule_and_fire", test_schedule_and_fire);
    runTest("TtlScheduler test_schedule_and_cancel", test_schedule_and_cancel);
    return failCount == 0 ? 0 : 1;
}

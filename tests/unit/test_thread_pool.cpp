#include "threadpool/thread_pool.hpp"
#include <iostream>
#include <atomic>
#include <chrono>
#include <string>

using namespace seatforge;
int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_tasks_run() {
    ThreadPool pool(4, 100);
    std::atomic<int> counter{0};
    const int N = 50;
    std::cout << "Submitting N=" << N << " tasks...\n";
    for(int i = 0; i < N; ++i) {
        pool.submit([&counter](){ counter++; });
    }
    pool.shutdown();
    std::cout << "Final counter value: " << counter.load() << ". ";
    if (counter.load() == N) {
        std::cout << "All N ran exactly once.\n";
        return true;
    }
    std::cout << "Mismatch.\n";
    return false;
}

bool test_backpressure() {
    ThreadPool pool(1, 2);
    std::cout << "Submitting tasks to fill capacity(2) + worker(1)...\n";
    pool.submit([](){ std::this_thread::sleep_for(std::chrono::milliseconds(100)); });
    pool.submit([](){ std::this_thread::sleep_for(std::chrono::milliseconds(100)); });
    pool.submit([](){ std::this_thread::sleep_for(std::chrono::milliseconds(100)); });
    
    std::cout << "Submitting 4th task, which should block...\n";
    auto start = std::chrono::steady_clock::now();
    pool.submit([](){}); 
    auto end = std::chrono::steady_clock::now();
    
    auto dur = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "(backpressure block duration: " << dur << "ms)\n";
    
    pool.shutdown();
    if (dur >= 20) {
        std::cout << "Backpressure proven with duration > 20ms.\n";
        return true;
    }
    return false;
}

bool test_shutdown_drains() {
    ThreadPool pool(2, 100);
    std::atomic<int> counter{0};
    const int N = 20;
    std::cout << "Submitting " << N << " slow tasks. Expected behavior: drain-to-completion on shutdown.\n";
    for(int i = 0; i < N; ++i) {
        pool.submit([&counter](){ 
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            counter++; 
        });
    }
    std::cout << "Calling shutdown()...\n";
    pool.shutdown(); 
    
    std::cout << "Expected tasks completed: " << N << ". Actual tasks completed: " << counter.load() << ".\n";
    if (counter.load() == N) {
        std::cout << "Drain-to-completion verified.\n";
        return true;
    }
    return false;
}

bool test_exception_safety() {
    ThreadPool pool(1, 10);
    std::atomic<int> counter{0};
    std::cout << "Submitted throwing task.\n";
    pool.submit([](){ throw std::runtime_error("dummy exception"); });
    std::cout << "Submitted normal task.\n";
    pool.submit([&counter](){ counter++; });
    
    std::cout << "Calling shutdown()...\n";
    pool.shutdown();
    std::cout << "Normal task completed, counter=" << counter.load() << ".\n";
    if (counter.load() == 1) {
        std::cout << "Pool survived and processed at least one MORE task successfully AFTER the exception-throwing task.\n";
        return true;
    }
    return false;
}

int main() {
    runTest("ThreadPool test_tasks_run", test_tasks_run);
    runTest("ThreadPool test_backpressure", test_backpressure);
    runTest("ThreadPool test_shutdown_drains", test_shutdown_drains);
    runTest("ThreadPool test_exception_safety", test_exception_safety);
    return failCount == 0 ? 0 : 1;
}

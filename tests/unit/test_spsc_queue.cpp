#include "pipeline/spsc_queue.hpp"
#include <iostream>
#include <thread>
#include <vector>

using namespace seatforge;
int failCount = 0;
void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_single_threaded() {
    SpscQueue<int, 4> q;
    std::cout << "Pushing 1, 2, 3 into capacity 4 (effective 3) queue...\n";
    if (!q.tryPush(1)) return false;
    if (!q.tryPush(2)) return false;
    if (!q.tryPush(3)) return false;
    std::cout << "Pushing 4th item... expected to fail due to full ring.\n";
    if (q.tryPush(4)) return false;
    
    std::cout << "Popping items...\n";
    int out = 0;
    if (!q.tryPop(out) || out != 1) return false;
    if (!q.tryPop(out) || out != 2) return false;
    if (!q.tryPop(out) || out != 3) return false;
    std::cout << "Popping from empty queue... expected to fail.\n";
    if (q.tryPop(out)) return false;
    std::cout << "FIFO order preserved.\n";
    return true;
}

bool test_multithreaded() {
    SpscQueue<int, 64> q;
    const int N = 100000;
    int wraps = N / 64;
    std::cout << "capacity=64, N=" << N << ", expected wraps=~" << wraps << "\n";
    std::cout << "Starting producer/consumer threads...\n";
    
    std::jthread producer([&]() {
        for(int i = 0; i < N; ++i) {
            while(!q.tryPush(i)) { /* spin */ }
        }
    });
    
    bool ok = true;
    std::jthread consumer([&]() {
        for(int i = 0; i < N; ++i) {
            int out = -1;
            while(!q.tryPop(out)) { /* spin */ }
            if (out != i) {
                ok = false;
            }
        }
    });
    
    producer.join();
    consumer.join();
    
    if (ok) {
        std::cout << "All " << N << " values received in exact FIFO order. Ring wrapped multiple times successfully.\n";
        return true;
    }
    return false;
}

int main() {
    runTest("SpscQueue test_single_threaded", test_single_threaded);
    runTest("SpscQueue test_multithreaded", test_multithreaded);
    return failCount == 0 ? 0 : 1;
}

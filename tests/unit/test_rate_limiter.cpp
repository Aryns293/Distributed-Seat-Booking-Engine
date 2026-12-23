#include "ratelimit/rate_limiter.hpp"
#include <iostream>
#include <thread>
#include <vector>
#include <fstream>
#include <sstream>
#include <atomic>
#include <cstdlib>

using namespace seatforge;
int failCount = 0;

std::string loadScriptFile(const std::string& path) {
    std::ifstream t(path);
    std::stringstream buffer;
    buffer << t.rdbuf();
    return buffer.str();
}

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_allow_deny_cycle() {
    RedisClient client("127.0.0.1", 6379);
    client.connect();
    std::string lua = loadScriptFile("scripts/redis/token_bucket.lua");
    client.loadScript(lua);
    
    DistributedRateLimiter rl(client, 3, 1.0);
    
    uint32_t clientId = 1000;
    client.rawCommand("DEL rl:client:1000"); // Explicit narrow reset
    
    std::cout << "  Hammering 4 requests (capacity is 3)\n";
    bool a = rl.allow(clientId);
    bool b = rl.allow(clientId);
    bool c = rl.allow(clientId);
    bool d = rl.allow(clientId);
    std::cout << "  Results: Req1=" << a << ", Req2=" << b << ", Req3=" << c << ", Req4=" << d << "\n";
    if (!a || !b || !c || d) return false;
    
    std::cout << "  Waiting 1.2s for bucket to refill (refill rate 1/sec)...\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));
    
    bool e = rl.allow(clientId);
    std::cout << "  After measured wait: Req5=" << e << "\n";
    
    return e == true;
}

bool test_distributed_correctness() {
    RedisClient client1("127.0.0.1", 6379);
    RedisClient client2("127.0.0.1", 6379);
    std::string lua = loadScriptFile("scripts/redis/token_bucket.lua");
    client1.loadScript(lua);
    client2.loadScript(lua);
    
    std::cout << "  Capacity: 10, Refill Rate: 0.0\n";
    DistributedRateLimiter rl1(client1, 10, 0.0); // 0 refill so it doesn't refill during loop
    DistributedRateLimiter rl2(client2, 10, 0.0);
    
    uint32_t sharedClientId = 2000;
    client1.rawCommand("DEL rl:client:2000"); // Explicit narrow reset
    
    std::atomic<int> allowCount1{0}, allowCount2{0};
    std::atomic<int> attemptCount1{0}, attemptCount2{0};
    
    auto worker1 = [&]() {
        for (int i = 0; i < 15; ++i) {
            attemptCount1++;
            if (rl1.allow(sharedClientId)) allowCount1++;
        }
    };
    
    auto worker2 = [&]() {
        for (int i = 0; i < 15; ++i) {
            attemptCount2++;
            if (rl2.allow(sharedClientId)) allowCount2++;
        }
    };
    
    std::jthread t1(worker1);
    std::jthread t2(worker2);
    t1.join();
    t2.join();
    
    std::cout << "  Two simulated gateway processes hammered the exact same Redis key concurrently.\n";
    std::cout << "  Gateway 1 attempted: " << attemptCount1.load() << " requests.\n";
    std::cout << "  Gateway 2 attempted: " << attemptCount2.load() << " requests.\n";
    std::cout << "  Combined allowed total across BOTH processes: " << (allowCount1.load() + allowCount2.load()) << " (Expected: 10)\n";
    return (allowCount1.load() + allowCount2.load()) == 10;
}

bool test_circuit_breaker() {
    RedisClient client("127.0.0.1", 6379);
    std::string lua = loadScriptFile("scripts/redis/token_bucket.lua");
    client.loadScript(lua);
    
    DistributedRateLimiter rl(client, 10, 1.0);
    uint32_t clientId = 3000;
    client.rawCommand("DEL rl:client:3000"); // Explicit narrow reset
    
    bool res1 = rl.allow(clientId);
    std::cout << "  Initial allow (Redis UP): " << res1 << "\n";
    
    std::cout << "  [Simulated Outage] Stopping real Redis server (wsl -t Ubuntu)...\n";
    std::system("wsl -t Ubuntu");
    std::this_thread::sleep_for(std::chrono::seconds(2)); // Give it more time to die
    
    std::cout << "  Circuit Breaker Trip Threshold (N): 3 consecutive failures\n";
    std::cout << "  Hammering with Redis DOWN...\n";
    for (int i = 0; i < 5; ++i) {
        rl.allow(clientId);
    }
    
    DistributedRateLimiter::CircuitState st = rl.getCircuitState();
    std::cout << "  Circuit state after failures: " << (int)st << " (Expected 1/Open)\n";
    if (st != DistributedRateLimiter::CircuitState::Open) return false;
    
    RedisClient::getAndResetNetworkAttemptCount(); // Clear any counts from before
    std::cout << "  Sending 10 requests during Open/cooldown window...\n";
    for(int i = 0; i < 10; ++i) {
        rl.allow(clientId); // Should fail-open immediately without hitting Redis
    }
    int networkCallsDuringCooldown = RedisClient::getAndResetNetworkAttemptCount();
    std::cout << "  Redis network attempts during 10 Open-state requests: " << networkCallsDuringCooldown << " (Expected: 0)\n";
    if (networkCallsDuringCooldown != 0) return false;
    
    std::cout << "  Waiting 6 seconds for circuit cooldown to pass...\n";
    std::this_thread::sleep_for(std::chrono::seconds(6));
    
    std::cout << "  [Recovery] Restarting real Redis server (wsl redis-server)...\n";
    std::system("wsl -d Ubuntu -e redis-server --daemonize yes");
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    std::cout << "  Sending trial request to test HalfOpen recovery...\n";
    bool trial = rl.allow(clientId);
    std::cout << "  Trial request allowed: " << trial << "\n";
    
    st = rl.getCircuitState();
    std::cout << "  Circuit state after recovery: " << (int)st << " (Expected 0/Closed)\n";
    
    return st == DistributedRateLimiter::CircuitState::Closed;
}

bool run_all_tests() {
    bool ok1 = false, ok2 = false, ok3 = false;
    runTest("test_allow_deny_cycle", test_allow_deny_cycle);
    ok1 = (failCount == 0);
    runTest("test_distributed_correctness", test_distributed_correctness);
    ok2 = (failCount == 0);
    runTest("test_circuit_breaker", test_circuit_breaker);
    ok3 = (failCount == 0);
    return ok1 && ok2 && ok3;
}

int main() {
    // Initial start of Redis just in case it's down or bound to 127.0.0.1
    std::system("wsl -t Ubuntu");
    std::this_thread::sleep_for(std::chrono::seconds(2));
    std::system("wsl -d Ubuntu -e redis-server --daemonize yes");
    std::this_thread::sleep_for(std::chrono::seconds(3));

    std::cout << "=== CONSECUTIVE SUITE RUN 1 ===\n";
    bool r1 = run_all_tests();
    
    std::cout << "\n=== CONSECUTIVE SUITE RUN 2 ===\n";
    bool r2 = run_all_tests();
    
    return (r1 && r2 && failCount == 0) ? 0 : 1;
}

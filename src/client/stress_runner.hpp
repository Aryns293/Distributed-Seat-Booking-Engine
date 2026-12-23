#pragma once
#include <string>

namespace seatforge {

class StressRunner {
public:
    StressRunner(const std::string& host, short port);
    
    // Throughput Mode: fixed pool of N persistent connections, hammers gateway for fixed duration
    void runThroughput(int threadCount, int durationSeconds);
    
    // Latency Mode: single connection, single op at a time, measures RTT
    void runLatency(int requestCount);

private:
    std::string host_;
    short port_;
};

}

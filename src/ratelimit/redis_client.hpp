#pragma once
#include <string>
#include <mutex>
#include "hiredis.h"

namespace seatforge {

class RedisClient {
public:
    RedisClient(const std::string& host, int port);
    ~RedisClient();

    // Attempts to connect/reconnect to Redis.
    bool connect();

    // Forcibly drops the connection.
    void disconnect();

    // Loads script into Redis script cache and saves SHA.
    bool loadScript(const std::string& scriptBody);

    struct EvalResult {
        bool success;
        bool allowed;
        double remainingTokens;
    };

    // Executes the pre-loaded script. If connection is dead, attempts one automatic reconnect.
    EvalResult evalCachedScript(const std::string& key, double capacity, double refillRate, double nowSec, double requested);

    // Executes a raw command (e.g. DEL)
    void rawCommand(const std::string& cmd);
    
    static int getAndResetNetworkAttemptCount();

private:
    std::string host_;
    int port_;
    redisContext* ctx_;
    std::string scriptSha_;
    std::string scriptBody_;
    std::mutex mutex_;
};

}

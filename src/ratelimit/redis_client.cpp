#include "redis_client.hpp"
#include <iostream>
#include <atomic>

namespace seatforge {

static std::atomic<int> g_networkAttempts{0};

int RedisClient::getAndResetNetworkAttemptCount() {
    return g_networkAttempts.exchange(0);
}

RedisClient::RedisClient(const std::string& host, int port)
    : host_(host), port_(port), ctx_(nullptr) {}

RedisClient::~RedisClient() {
    disconnect();
}

void RedisClient::disconnect() {
    if (ctx_) {
        redisFree(ctx_);
        ctx_ = nullptr;
    }
}

bool RedisClient::connect() {
    disconnect();
    
    struct timeval timeout = { 1, 500000 }; // 1.5s timeout
    g_networkAttempts++;
    ctx_ = redisConnectWithTimeout(host_.c_str(), port_, timeout);
    
    if (ctx_ == nullptr || ctx_->err) {
        if (ctx_) {
            std::cerr << "Redis connect error: " << ctx_->errstr << "\n";
            redisFree(ctx_);
            ctx_ = nullptr;
        }
        return false;
    }
    
    // Automatically reload script on reconnect if one was configured
    if (!scriptBody_.empty()) {
        g_networkAttempts++;
        redisReply* reply = (redisReply*)redisCommand(ctx_, "SCRIPT LOAD %s", scriptBody_.c_str());
        if (reply && reply->type == REDIS_REPLY_STRING) {
            scriptSha_ = reply->str;
        }
        if (reply) freeReplyObject(reply);
    }
    
    return true;
}

bool RedisClient::loadScript(const std::string& scriptBody) {
    std::lock_guard<std::mutex> lock(mutex_);
    scriptBody_ = scriptBody;
    
    if (!ctx_ && !connect()) return false;
    
    g_networkAttempts++;
    redisReply* reply = (redisReply*)redisCommand(ctx_, "SCRIPT LOAD %s", scriptBody.c_str());
    
    if (!reply || ctx_->err) {
        if (connect()) {
            if (reply) freeReplyObject(reply);
            g_networkAttempts++;
            reply = (redisReply*)redisCommand(ctx_, "SCRIPT LOAD %s", scriptBody.c_str());
        }
    }
    
    bool success = false;
    if (reply && reply->type == REDIS_REPLY_STRING) {
        scriptSha_ = reply->str;
        success = true;
    }
    if (reply) freeReplyObject(reply);
    return success;
}

RedisClient::EvalResult RedisClient::evalCachedScript(const std::string& key, double capacity, double refillRate, double nowSec, double requested) {
    std::lock_guard<std::mutex> lock(mutex_);
    EvalResult res{false, false, 0.0};
    
    if (!ctx_ && !connect()) return res;
    if (scriptSha_.empty()) return res;
    
    std::string capStr = std::to_string(capacity);
    std::string refillStr = std::to_string(refillRate);
    std::string nowStr = std::to_string(nowSec);
    std::string reqStr = std::to_string(requested);
    
    g_networkAttempts++;
    redisReply* reply = (redisReply*)redisCommand(ctx_, 
        "EVALSHA %s 1 %s %s %s %s %s", 
        scriptSha_.c_str(), key.c_str(), 
        capStr.c_str(), refillStr.c_str(), nowStr.c_str(), reqStr.c_str());
        
    if (!reply || ctx_->err) {
        // Attempt a single reconnect and retry
        if (connect()) {
            if (reply) freeReplyObject(reply);
            g_networkAttempts++;
            reply = (redisReply*)redisCommand(ctx_, 
                "EVALSHA %s 1 %s %s %s %s %s", 
                scriptSha_.c_str(), key.c_str(), 
                capStr.c_str(), refillStr.c_str(), nowStr.c_str(), reqStr.c_str());
        }
    }
    
    if (reply && reply->type == REDIS_REPLY_ARRAY && reply->elements == 2) {
        res.success = true;
        res.allowed = (reply->element[0]->integer == 1);
        
        if (reply->element[1]->type == REDIS_REPLY_STRING) {
            res.remainingTokens = std::stod(reply->element[1]->str);
        } else if (reply->element[1]->type == REDIS_REPLY_INTEGER) {
            res.remainingTokens = static_cast<double>(reply->element[1]->integer);
        }
    }
    
    if (reply) freeReplyObject(reply);
    return res;
}

void RedisClient::rawCommand(const std::string& cmd) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_ && !connect()) return;
    
    g_networkAttempts++;
    redisReply* reply = (redisReply*)redisCommand(ctx_, cmd.c_str());
    if (!reply || ctx_->err) {
        if (connect()) {
            if (reply) freeReplyObject(reply);
            g_networkAttempts++;
            reply = (redisReply*)redisCommand(ctx_, cmd.c_str());
        }
    }
    if (reply) freeReplyObject(reply);
}

}

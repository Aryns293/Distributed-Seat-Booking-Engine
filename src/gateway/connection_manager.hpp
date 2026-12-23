#pragma once
#include <set>
#include <memory>
#include <mutex>

namespace seatforge {

class Session;

class ConnectionManager {
public:
    void join(std::shared_ptr<Session> session);
    void leave(std::shared_ptr<Session> session);
    void stopAll();

private:
    std::set<std::shared_ptr<Session>> sessions_;
    std::mutex mutex_;
};

}

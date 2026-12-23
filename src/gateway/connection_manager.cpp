#include "connection_manager.hpp"
#include "session.hpp"

namespace seatforge {

void ConnectionManager::join(std::shared_ptr<Session> session) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.insert(session);
}

void ConnectionManager::leave(std::shared_ptr<Session> session) {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(session);
}

void ConnectionManager::stopAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto c : sessions_) {
        c->stop();
    }
    sessions_.clear();
}

}

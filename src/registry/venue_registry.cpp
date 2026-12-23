#include "venue_registry.hpp"
#include "engine/replay_engine.hpp"
#include <stdexcept>

namespace seatforge {

void VenueRegistry::createVenue(const std::string& venueName, size_t numSeats, const std::string& walFilePath) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (venues_.find(venueName) != venues_.end()) {
        throw std::runtime_error("Venue already exists: " + venueName);
    }
    
    VenueState state;
    state.seatMap = std::make_unique<SeatMap>(numSeats);
    state.wal = std::make_unique<Wal>(walFilePath);
    
    // Recovery-on-creation
    ReplayEngine::replay(*state.wal, *state.seatMap);
    
    venues_[venueName] = std::move(state);
}

SeatMap& VenueRegistry::getSeatMap(const std::string& venueName) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = venues_.find(venueName);
    if (it == venues_.end()) {
        throw std::runtime_error("Venue not found: " + venueName);
    }
    return *it->second.seatMap;
}

Wal& VenueRegistry::getWal(const std::string& venueName) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = venues_.find(venueName);
    if (it == venues_.end()) {
        throw std::runtime_error("Venue not found: " + venueName);
    }
    return *it->second.wal;
}

bool VenueRegistry::venueExists(const std::string& venueName) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return venues_.find(venueName) != venues_.end();
}

}

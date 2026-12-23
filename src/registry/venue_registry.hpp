#pragma once
#include <string>
#include <unordered_map>
#include <mutex>
#include <memory>
#include "engine/seat_map.hpp"
#include "pipeline/wal.hpp"

namespace seatforge {

struct VenueState {
    std::unique_ptr<SeatMap> seatMap;
    std::unique_ptr<Wal> wal;
};

class VenueRegistry {
public:
    void createVenue(const std::string& venueName, size_t numSeats, const std::string& walFilePath);
    SeatMap& getSeatMap(const std::string& venueName);
    Wal& getWal(const std::string& venueName);
    bool venueExists(const std::string& venueName) const;

private:
    std::unordered_map<std::string, VenueState> venues_;
    mutable std::mutex mutex_;
};

}

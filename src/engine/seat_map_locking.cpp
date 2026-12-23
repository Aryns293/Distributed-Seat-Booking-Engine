#include "seat_map_locking.hpp"

namespace seatforge {

SeatMapLocking::SeatMapLocking(size_t numSeats) {
    if (numSeats == 0) {
        throw std::invalid_argument("numSeats must be greater than 0");
    }
    seats_.resize(numSeats, SeatRecord{SeatStatus::Free, 0, 0});
}

bool SeatMapLocking::tryHold(uint32_t seatId, uint32_t clientId, uint32_t& outHoldToken) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    if (seat.status != SeatStatus::Free) {
        return false;
    }
    
    seat.status = SeatStatus::Held;
    seat.holderId = clientId;
    seat.version = (seat.version + 1) & 0xFFFFFF;
    
    outHoldToken = seat.version;
    return true;
}

bool SeatMapLocking::release(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    if (seat.status != SeatStatus::Held || seat.holderId != clientId || seat.version != (holdToken & 0xFFFFFF)) {
        return false;
    }
    
    seat.status = SeatStatus::Free;
    seat.holderId = 0;
    seat.version = (seat.version + 1) & 0xFFFFFF;
    
    return true;
}

bool SeatMapLocking::confirm(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    if (seat.status != SeatStatus::Held || seat.holderId != clientId || seat.version != (holdToken & 0xFFFFFF)) {
        return false;
    }
    
    seat.status = SeatStatus::Booked;
    seat.holderId = clientId;
    seat.version = (seat.version + 1) & 0xFFFFFF;
    
    return true;
}

SeatStatus SeatMapLocking::getStatus(uint32_t seatId) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (seatId >= seats_.size()) {
        return SeatStatus::Invalid;
    }
    return seats_[seatId].status;
}

size_t SeatMapLocking::numSeats() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return seats_.size();
}

}

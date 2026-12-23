#include "seat_map.hpp"

namespace seatforge {


uint64_t encodeSeat(const SeatRecord& r) noexcept {
    uint64_t status = static_cast<uint64_t>(r.status) & 0xFF;
    uint64_t holderId = static_cast<uint64_t>(r.holderId) & 0xFFFFFFFF;
    uint64_t version = static_cast<uint64_t>(r.version) & 0xFFFFFF;
    return (status << 56) | (holderId << 24) | version;
}

SeatRecord decodeSeat(uint64_t packed) noexcept {
    SeatRecord r;
    r.status = static_cast<SeatStatus>((packed >> 56) & 0xFF);
    r.holderId = static_cast<uint32_t>((packed >> 24) & 0xFFFFFFFF);
    r.version = static_cast<uint32_t>(packed & 0xFFFFFF);
    return r;
}

SeatMap::SeatMap(size_t numSeats) : seats_(numSeats == 0 ? throw std::invalid_argument("numSeats must be greater than 0") : numSeats) {
    for (size_t i = 0; i < numSeats; ++i) {
        SeatRecord initial{SeatStatus::Free, 0, 0};
        seats_[i].store(encodeSeat(initial), std::memory_order_relaxed);
    }
}

bool SeatMap::tryHold(uint32_t seatId, uint32_t clientId, uint32_t& outHoldToken) {
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    uint64_t current = seat.load(std::memory_order_relaxed);
    
    while (true) {
        SeatRecord r = decodeSeat(current);
        if (r.status != SeatStatus::Free) {
            return false;
        }
        
        SeatRecord next = r;
        next.status = SeatStatus::Held;
        next.holderId = clientId;
        next.version = (r.version + 1) & 0xFFFFFF;
        
        uint64_t nextPacked = encodeSeat(next);
        if (seat.compare_exchange_weak(current, nextPacked, std::memory_order_acq_rel, std::memory_order_relaxed)) {
            outHoldToken = next.version;
            return true;
        }
    }
}

bool SeatMap::release(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    uint64_t current = seat.load(std::memory_order_relaxed);
    
    while (true) {
        SeatRecord r = decodeSeat(current);
        if (r.status != SeatStatus::Held || r.holderId != clientId || r.version != (holdToken & 0xFFFFFF)) {
            return false;
        }
        
        SeatRecord next = r;
        next.status = SeatStatus::Free;
        next.holderId = 0;
        next.version = (r.version + 1) & 0xFFFFFF;
        
        uint64_t nextPacked = encodeSeat(next);
        if (seat.compare_exchange_weak(current, nextPacked, std::memory_order_acq_rel, std::memory_order_relaxed)) {
            return true;
        }
    }
}

bool SeatMap::confirm(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    if (seatId >= seats_.size() || clientId == 0) {
        return false;
    }
    
    auto& seat = seats_[seatId];
    uint64_t current = seat.load(std::memory_order_relaxed);
    
    while (true) {
        SeatRecord r = decodeSeat(current);
        if (r.status != SeatStatus::Held || r.holderId != clientId || r.version != (holdToken & 0xFFFFFF)) {
            return false;
        }
        
        SeatRecord next = r;
        next.status = SeatStatus::Booked;
        next.holderId = clientId;
        next.version = (r.version + 1) & 0xFFFFFF;
        
        uint64_t nextPacked = encodeSeat(next);
        if (seat.compare_exchange_weak(current, nextPacked, std::memory_order_acq_rel, std::memory_order_relaxed)) {
            return true;
        }
    }
}

SeatStatus SeatMap::getStatus(uint32_t seatId) const {
    if (seatId >= seats_.size()) {
        return SeatStatus::Invalid;
    }
    return decodeSeat(seats_[seatId].load(std::memory_order_relaxed)).status;
}

size_t SeatMap::numSeats() const noexcept {
    return seats_.size();
}

SeatRecord SeatMap::getRecordForTest(uint32_t seatId) const {
    if (seatId >= seats_.size()) return SeatRecord{SeatStatus::Invalid, 0, 0};
    return decodeSeat(seats_[seatId].load(std::memory_order_relaxed));
}

void SeatMap::forceSetForReplay(uint32_t seatId, const SeatRecord& record) {
    if (seatId < seats_.size()) {
        seats_[seatId].store(encodeSeat(record), std::memory_order_relaxed);
    }
}

}

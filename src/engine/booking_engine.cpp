#include "booking_engine.hpp"

namespace seatforge {

BookingEngine::BookingEngine(VenueRegistry& registry, const std::string& venueName, ThreadPool& pool, std::chrono::milliseconds holdTtl)
    : registry_(registry), venueName_(venueName), scheduler_(holdTtl, pool) {
    
}

bool BookingEngine::holdSeat(uint32_t seatId, uint32_t clientId, uint32_t& outHoldToken) {
    SeatMap& map = registry_.getSeatMap(venueName_);
    Wal& wal = registry_.getWal(venueName_);
    
    if (map.tryHold(seatId, clientId, outHoldToken)) {
        wal.append(WalEvent{nextSeq(), seatId, clientId, outHoldToken, SeatStatus::Held, nowNanos()});
        
        scheduler_.scheduleExpiry(seatId, clientId, outHoldToken, [this, seatId, clientId, outHoldToken]() {
            this->releaseSeat(seatId, clientId, outHoldToken);
        });
        return true;
    }
    return false;
}

bool BookingEngine::releaseSeat(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    SeatMap& map = registry_.getSeatMap(venueName_);
    Wal& wal = registry_.getWal(venueName_);
    
    scheduler_.cancelExpiry(seatId, holdToken); 
    
    if (map.release(seatId, clientId, holdToken)) {
        uint32_t newVersion = (holdToken + 1) & 0xFFFFFF;
        wal.append(WalEvent{nextSeq(), seatId, 0, newVersion, SeatStatus::Free, nowNanos()});
        return true;
    }
    return false;
}

bool BookingEngine::confirmSeat(uint32_t seatId, uint32_t clientId, uint32_t holdToken) {
    SeatMap& map = registry_.getSeatMap(venueName_);
    Wal& wal = registry_.getWal(venueName_);
    
    scheduler_.cancelExpiry(seatId, holdToken);
    
    if (map.confirm(seatId, clientId, holdToken)) {
        uint32_t newVersion = (holdToken + 1) & 0xFFFFFF;
        wal.append(WalEvent{nextSeq(), seatId, clientId, newVersion, SeatStatus::Booked, nowNanos()});
        return true;
    }
    return false;
}

}

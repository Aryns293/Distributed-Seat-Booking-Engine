#pragma once
#include "seat_map.hpp" // For SeatStatus, SeatRecord
#include <vector>
#include <mutex>
#include <cstdint>
#include <stdexcept>

namespace seatforge {

class SeatMapLocking {
public:
    explicit SeatMapLocking(size_t numSeats);

    SeatMapLocking(const SeatMapLocking&) = delete;
    SeatMapLocking& operator=(const SeatMapLocking&) = delete;

    bool tryHold(uint32_t seatId, uint32_t clientId, uint32_t& outHoldToken);
    bool release(uint32_t seatId, uint32_t clientId, uint32_t holdToken);
    bool confirm(uint32_t seatId, uint32_t clientId, uint32_t holdToken);

    SeatStatus getStatus(uint32_t seatId) const;
    size_t numSeats() const noexcept;

private:
    // ONE mutex for the WHOLE map (not per-seat) — naive/simple comparison point against lock-free
    mutable std::mutex mutex_;
    std::vector<SeatRecord> seats_;
};

}

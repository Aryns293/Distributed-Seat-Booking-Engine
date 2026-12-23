#pragma once
#include <cstdint>
#include "engine/seat_map.hpp" // For SeatStatus

namespace seatforge {

#pragma pack(push, 1)
struct WalEvent {
    uint64_t sequenceNumber;
    uint32_t seatId;
    uint32_t clientId;
    uint32_t version;
    SeatStatus resultStatus;
    int64_t  timestampNanos; // std::chrono::steady_clock chosen for monotonic timestamps within the same machine (not synced across machines, but better for replay ordering than wall-clock changes)
};
#pragma pack(pop)

}

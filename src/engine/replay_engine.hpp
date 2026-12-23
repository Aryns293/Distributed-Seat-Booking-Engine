#pragma once
#include "pipeline/wal.hpp"
#include "engine/seat_map.hpp"

namespace seatforge {

class ReplayEngine {
public:
    static size_t replay(const Wal& wal, SeatMap& targetMap);
};

}

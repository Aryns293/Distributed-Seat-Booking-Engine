#include "replay_engine.hpp"

namespace seatforge {

size_t ReplayEngine::replay(const Wal& wal, SeatMap& targetMap) {
    std::vector<WalEvent> events = wal.readAll();
    for (const auto& ev : events) {
        SeatRecord record;
        record.status = ev.resultStatus;
        record.holderId = ev.clientId;
        record.version = ev.version;
        targetMap.forceSetForReplay(ev.seatId, record);
    }
    return events.size();
}

}

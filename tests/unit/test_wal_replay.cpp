#include "pipeline/wal.hpp"
#include "engine/replay_engine.hpp"
#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <iomanip>

using namespace seatforge;
int failCount = 0;
void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

std::string statusToString(SeatStatus s) {
    if (s == SeatStatus::Free) return "Free";
    if (s == SeatStatus::Held) return "Held";
    if (s == SeatStatus::Booked) return "Booked";
    return "Invalid";
}

bool run_crash_recovery_run(const std::string& prefix) {
    std::cout << prefix << "\n";
    std::cout << "Explicitly calling wal.reset() to narrow-scope reset WAL file.\n";
    Wal wal("test_wal.bin");
    wal.reset();
    
    SeatMap liveMap(10);
    uint32_t t1 = 0, t2 = 0, t3 = 0;
    auto now = []() { return std::chrono::steady_clock::now().time_since_epoch().count(); };
    
    std::cout << "Operation sequence applied:\n";
    liveMap.tryHold(3, 42, t1);
    wal.append(WalEvent{1, 3, 42, t1, SeatStatus::Held, now()});
    std::cout << " - Hold seat 3 -> Held (holderId: 42)\n";
    
    liveMap.tryHold(7, 43, t2);
    wal.append(WalEvent{2, 7, 43, t2, SeatStatus::Held, now()});
    std::cout << " - Hold seat 7 -> Held (holderId: 43)\n";
    
    liveMap.release(3, 42, t1);
    wal.append(WalEvent{3, 3, 0, (t1+1)&0xFFFFFF, SeatStatus::Free, now()});
    std::cout << " - Release seat 3 -> Free (holderId: 0)\n";
    
    liveMap.confirm(7, 43, t2);
    wal.append(WalEvent{4, 7, 43, (t2+1)&0xFFFFFF, SeatStatus::Booked, now()});
    std::cout << " - Confirm seat 7 -> Booked (holderId: 43)\n";
    
    liveMap.tryHold(3, 44, t3);
    wal.append(WalEvent{5, 3, 44, t3, SeatStatus::Held, now()});
    std::cout << " - Hold seat 3 again -> Held (holderId: 44)\n";
    
    std::cout << "Pre-crash snapshot:\n";
    std::vector<SeatRecord> snapshot;
    for (int i = 0; i < 10; ++i) {
        SeatRecord r = liveMap.getRecordForTest(i);
        snapshot.push_back(r);
        std::cout << " - Seat " << i << ": " << statusToString(r.status) << ", holderId=" << r.holderId << "\n";
    }
    
    std::cout << "Simulating crash: discarding in-memory SeatMap\n";
    
    SeatMap freshMap(10);
    Wal walReader("test_wal.bin");
    size_t replayed = ReplayEngine::replay(walReader, freshMap);
    std::cout << "Replayed " << replayed << " events.\n";
    
    std::cout << "Post-replay snapshot & Match validation:\n";
    bool allMatched = true;
    for (int i = 0; i < 10; ++i) {
        SeatRecord rec = freshMap.getRecordForTest(i);
        SeatRecord orig = snapshot[i];
        
        bool match = (rec.status == orig.status && rec.holderId == orig.holderId && rec.version == orig.version);
        if (!match) allMatched = false;
        
        std::cout << " - Seat " << i << ": " << statusToString(rec.status) << ", holderId=" << rec.holderId 
                  << " -> " << (match ? "[MATCH]" : "[MISMATCH]") << "\n";
    }
    
    return allMatched;
}

bool test_crash_recovery() {
    if (!run_crash_recovery_run("Crash Recovery Run 1")) return false;
    std::cout << "\n";
    if (!run_crash_recovery_run("Crash Recovery Run 2 (Consecutive)")) return false;
    return true;
}

bool test_partial_trailing_record() {
    std::cout << "Explicitly calling wal.reset() for partial record test.\n";
    Wal wal("test_partial.bin");
    wal.reset();
    
    size_t evtSize = sizeof(WalEvent);
    std::cout << "Writing 2 complete records (sizeof=" << evtSize << ", total=" << evtSize * 2 << " bytes).\n";
    wal.append(WalEvent{1, 1, 1, 1, SeatStatus::Held, 0});
    wal.append(WalEvent{2, 2, 2, 2, SeatStatus::Held, 0});
    
    std::cout << "Appending 5 extra/partial bytes.\n";
    std::ofstream out("test_partial.bin", std::ios::binary | std::ios::app);
    out.write("ABCDE", 5);
    out.flush();
    out.close();
    
    Wal walReader("test_partial.bin");
    std::cout << "Calling wal.readAll()...\n";
    auto events = walReader.readAll();
    std::cout << "Expected 2 records. Actual records read: " << events.size() << ".\n";
    
    if (events.size() != 2) return false;
    if (events[0].sequenceNumber != 1 || events[1].sequenceNumber != 2) return false;
    
    std::cout << "Successfully ignored partial bytes.\n";
    return true;
}

int main() {
    runTest("WAL test_crash_recovery", test_crash_recovery);
    runTest("WAL test_partial_trailing_record", test_partial_trailing_record);
    return failCount == 0 ? 0 : 1;
}

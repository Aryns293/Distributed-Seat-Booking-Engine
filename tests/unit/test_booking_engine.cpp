#include "engine/booking_engine.hpp"
#include <iostream>
#include <vector>
#include <thread>
#include <latch>
#include <atomic>
#include <string>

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

bool test_contention_run() {
    VenueRegistry reg;
    reg.createVenue("ContentionVenue", 10, "contention_wal.bin");
    ThreadPool pool(4, 1000);
    BookingEngine engine(reg, "ContentionVenue", pool, std::chrono::seconds(30));
    
    std::latch startLatch(100);
    std::vector<std::jthread> threads;
    std::atomic<int> successCount{0};
    
    for (int i = 0; i < 100; ++i) {
        threads.emplace_back([&, i]() {
            startLatch.count_down();
            startLatch.wait();
            uint32_t token = 0;
            if (engine.holdSeat(5, 1000 + i, token)) {
                successCount++;
            }
        });
    }
    
    for (auto& t : threads) t.join();
    
    std::cout << "Successful holds: " << successCount.load() << "\n";
    
    Wal& wal = reg.getWal("ContentionVenue");
    auto events = wal.readAll();
    int holdEventsForSeat5 = 0;
    for (const auto& ev : events) {
        if (ev.seatId == 5 && ev.resultStatus == SeatStatus::Held) {
            holdEventsForSeat5++;
        }
    }
    std::cout << "WAL events for Seat 5 Hold: " << holdEventsForSeat5 << "\n";
    
    return successCount.load() == 1 && holdEventsForSeat5 == 1;
}

bool test_full_stack_contention() {
    std::cout << "Running 20x Full-Stack Contention tests...\n";
    for (int i = 0; i < 20; ++i) {
        {
            Wal tempWal("contention_wal.bin");
            tempWal.reset();
        }
        if (!test_contention_run()) return false;
    }
    return true;
}

bool run_crash_recovery_test_run(const std::string& prefix) {
    std::cout << prefix << "\n";
    {
        Wal tempWal("booking_crash_wal.bin");
        tempWal.reset();
    }
    
    std::vector<SeatRecord> snapshot;
    {
        ThreadPool pool(2, 100);
        VenueRegistry reg;
        reg.createVenue("CrashVenue", 10, "booking_crash_wal.bin");
        BookingEngine engine(reg, "CrashVenue", pool, std::chrono::seconds(30));
        
        uint32_t token1 = 0, token2 = 0;
        engine.holdSeat(2, 42, token1);
        engine.holdSeat(7, 43, token2);
        
        engine.confirmSeat(2, 42, token1);
        
        SeatMap& sm = reg.getSeatMap("CrashVenue");
        std::cout << "Pre-crash snapshot:\n";
        for (int i = 0; i < 10; ++i) {
            SeatRecord r = sm.getRecordForTest(i);
            snapshot.push_back(r);
            std::cout << " - Seat " << i << ": " << statusToString(r.status) << ", holderId=" << r.holderId << "\n";
        }
        
        std::cout << "Simulating crash: discarding BookingEngine + VenueRegistry entirely\n";
    }
    
    std::cout << "Constructing BRAND NEW VenueRegistry pointed at SAME WAL\n";
    ThreadPool pool2(2, 100);
    VenueRegistry reg2;
    reg2.createVenue("CrashVenue", 10, "booking_crash_wal.bin");
    BookingEngine engine2(reg2, "CrashVenue", pool2, std::chrono::seconds(30));
    
    SeatMap& sm2 = reg2.getSeatMap("CrashVenue");
    std::cout << "Post-replay snapshot & Match validation:\n";
    bool allMatched = true;
    for (int i = 0; i < 10; ++i) {
        SeatRecord rec = sm2.getRecordForTest(i);
        SeatRecord orig = snapshot[i];
        
        bool match = (rec.status == orig.status && rec.holderId == orig.holderId && rec.version == orig.version);
        if (!match) allMatched = false;
        
        std::cout << " - Seat " << i << ": " << statusToString(rec.status) << ", holderId=" << rec.holderId 
                  << " -> " << (match ? "[MATCH]" : "[MISMATCH]") << "\n";
    }
    
    return allMatched;
}

bool test_full_stack_crash_recovery() {
    if (!run_crash_recovery_test_run("Run 1")) return false;
    std::cout << "\n";
    if (!run_crash_recovery_test_run("Run 2 (Consecutive)")) return false;
    return true;
}

bool test_ttl_expiry_e2e() {
    {
        Wal tempWal("ttl_e2e_wal.bin");
        tempWal.reset();
    }
    ThreadPool pool(2, 100);
    VenueRegistry reg;
    reg.createVenue("TtlVenue", 10, "ttl_e2e_wal.bin");
    BookingEngine engine(reg, "TtlVenue", pool, std::chrono::milliseconds(200));
    
    uint32_t token = 0;
    engine.holdSeat(4, 99, token);
    
    SeatMap& sm = reg.getSeatMap("TtlVenue");
    if (sm.getRecordForTest(4).status != SeatStatus::Held) return false;
    
    std::cout << "Waiting 300ms for TTL expiry...\n";
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    
    SeatRecord r = sm.getRecordForTest(4);
    std::cout << "Seat 4 status after TTL: " << statusToString(r.status) << "\n";
    if (r.status != SeatStatus::Free) return false;
    
    Wal& wal = reg.getWal("TtlVenue");
    auto events = wal.readAll();
    bool foundRelease = false;
    for (const auto& ev : events) {
        if (ev.seatId == 4 && ev.resultStatus == SeatStatus::Free) {
            foundRelease = true;
        }
    }
    std::cout << "Corresponding released-by-expiry WalEvent found: " << (foundRelease ? "true" : "false") << "\n";
    return foundRelease;
}

bool test_exact_moment_race() {
    std::cout << "Running 100 exact-moment race trials...\n";
    int bookedCount = 0;
    int freeCount = 0;
    for (int i = 0; i < 100; ++i) {
        {
            Wal tempWal("race_wal.bin");
            tempWal.reset();
        }
        ThreadPool pool(4, 100);
        VenueRegistry reg;
        reg.createVenue("RaceVenue", 1, "race_wal.bin");
        // Tightening TTL to 5ms and jitter to 4-6ms for a tighter race
        BookingEngine engine(reg, "RaceVenue", pool, std::chrono::milliseconds(5));
        
        uint32_t token = 0;
        engine.holdSeat(0, 55, token);
        
        auto start = std::chrono::steady_clock::now();
        int targetMs = 13 + (i % 5);
        while(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < targetMs) {
            std::this_thread::yield();
        }
        
        std::jthread t([&]() {
            engine.confirmSeat(0, 55, token);
        });
        t.join();
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        SeatRecord finalRec = reg.getSeatMap("RaceVenue").getRecordForTest(0);
        if (finalRec.status == SeatStatus::Booked) {
            bookedCount++;
        } else if (finalRec.status == SeatStatus::Free) {
            freeCount++;
        } else {
            std::cout << "Corrupted intermediate state on trial " << i << "!\n";
            return false;
        }
    }
    std::cout << "100 trials completed safely. End state Booked: " << bookedCount << ", Free: " << freeCount << "\n";
    return true;
}

bool test_rejected_request_wal() {
    {
        Wal tempWal("reject_wal.bin");
        tempWal.reset();
    }
    ThreadPool pool(2, 100);
    VenueRegistry reg;
    reg.createVenue("RejectVenue", 10, "reject_wal.bin");
    BookingEngine engine(reg, "RejectVenue", pool, std::chrono::seconds(30));
    
    uint32_t token1 = 0;
    engine.holdSeat(3, 11, token1);
    
    Wal& wal = reg.getWal("RejectVenue");
    size_t countBefore = wal.readAll().size();
    
    std::cout << "Attempting to hold already-held seat...\n";
    uint32_t token2 = 0;
    bool success = engine.holdSeat(3, 22, token2);
    std::cout << "Hold success: " << (success ? "true" : "false") << "\n";
    
    size_t countAfter = wal.readAll().size();
    std::cout << "WAL count before: " << countBefore << ", after: " << countAfter << "\n";
    
    return !success && (countBefore == countAfter);
}

int main() {
    runTest("BookingEngine test_full_stack_contention", test_full_stack_contention);
    runTest("BookingEngine test_full_stack_crash_recovery", test_full_stack_crash_recovery);
    runTest("BookingEngine test_ttl_expiry_e2e", test_ttl_expiry_e2e);
    runTest("BookingEngine test_exact_moment_race", test_exact_moment_race);
    runTest("BookingEngine test_rejected_request_wal", test_rejected_request_wal);
    return failCount == 0 ? 0 : 1;
}

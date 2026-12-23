#include "registry/venue_registry.hpp"
#include <iostream>
#include <string>

using namespace seatforge;
int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_create_and_recover() {
    std::cout << "Creating WAL with pre-existing event...\n";
    {
        Wal wal("registry_test_wal.bin");
        wal.reset();
        wal.append(WalEvent{1, 5, 42, 1, SeatStatus::Held, 0});
    }
    
    VenueRegistry reg;
    std::cout << "Creating venue (should trigger recovery)...\n";
    reg.createVenue("Arena", 10, "registry_test_wal.bin");
    
    SeatMap& sm = reg.getSeatMap("Arena");
    auto rec = sm.getRecordForTest(5);
    std::cout << "Seat 5 status: " << (int)rec.status << ", holder: " << rec.holderId << "\n";
    if (rec.status == SeatStatus::Held && rec.holderId == 42) {
        std::cout << "State successfully recovered by VenueRegistry!\n";
        return true;
    }
    return false;
}

int main() {
    runTest("VenueRegistry test_create_and_recover", test_create_and_recover);
    return failCount == 0 ? 0 : 1;
}

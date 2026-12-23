#include "engine/risk_checker.hpp"
#include "registry/venue_registry.hpp"
#include <iostream>

using namespace seatforge;
int failCount = 0;

void runTest(const std::string& name, bool (*testFn)()) {
    std::cout << "\n--- Running " << name << " ---\n";
    if (testFn()) std::cout << name << " [PASS]\n";
    else { std::cout << name << " [FAIL]\n"; failCount++; }
}

bool test_rejection_paths() {
    {
        Wal temp("risk_wal.bin");
        temp.reset();
    }
    ThreadPool pool(2, 100);
    VenueRegistry reg;
    reg.createVenue("RiskVenue", 10, "risk_wal.bin");
    BookingEngine engine(reg, "RiskVenue", pool, std::chrono::seconds(30));
    
    RiskChecker checker(engine, 10, 10, 2, std::chrono::seconds(1));
    
    Wal& wal = reg.getWal("RiskVenue");
    uint32_t token = 0;
    
    std::cout << "\n[Rejection Path 1: Invalid Input]\n";
    std::cout << "  Attempting to hold seatId=999 (max seats is 10).\n";
    size_t countBefore = wal.readAll().size();
    auto res1 = checker.checkAndHold(999, 1, 101, token);
    size_t countAfter = wal.readAll().size();
    std::cout << "  Outcome: " << (res1 == RiskChecker::RequestOutcome::RejectedInvalidInput ? "RejectedInvalidInput" : "Other") << "\n";
    std::cout << "  WAL count before: " << countBefore << ", after: " << countAfter << "\n";
    if (res1 != RiskChecker::RequestOutcome::RejectedInvalidInput || countBefore != countAfter) return false;
    
    std::cout << "\n[Interlude: Legitimate Request]\n";
    std::cout << "  Attempting to hold valid seatId=1, clientId=1, requestId=102.\n";
    countBefore = wal.readAll().size();
    auto res2 = checker.checkAndHold(1, 1, 102, token);
    countAfter = wal.readAll().size();
    std::cout << "  Outcome: " << (res2 == RiskChecker::RequestOutcome::Accepted ? "Accepted" : "Other") << "\n";
    std::cout << "  WAL count before: " << countBefore << ", after: " << countAfter << "\n";
    if (res2 != RiskChecker::RequestOutcome::Accepted || countAfter != countBefore + 1) return false;

    std::cout << "\n[Rejection Path 2: Duplicate Request]\n";
    std::cout << "  Attempting to send exact same requestId=102 for clientId=1.\n";
    countBefore = wal.readAll().size();
    uint32_t tokenDuplicate = 0;
    auto res3 = checker.checkAndHold(1, 1, 102, tokenDuplicate);
    countAfter = wal.readAll().size();
    std::cout << "  Outcome: " << (res3 == RiskChecker::RequestOutcome::Accepted ? "Accepted (Cached)" : "Other") << "\n";
    std::cout << "  Returned token matches original: " << (tokenDuplicate == token ? "true" : "false") << "\n";
    std::cout << "  WAL count before: " << countBefore << ", after: " << countAfter << " (No extra event written)\n";
    if (res3 != RiskChecker::RequestOutcome::Accepted || tokenDuplicate != token || countBefore != countAfter) return false;
    
    std::cout << "\n[Interlude: More Legitimate Requests (Different Client)]\n";
    std::cout << "  Client 2 sends requestId=201, seatId=2.\n";
    checker.checkAndHold(2, 2, 201, token);
    std::cout << "  Client 2 sends requestId=202, seatId=3.\n";
    checker.checkAndHold(3, 2, 202, token);
    
    std::cout << "\n[Rejection Path 3: Rate Limited]\n";
    std::cout << "  Client 2 sends 3rd request (requestId=203, seatId=4) within 1s window (limit is 2).\n";
    countBefore = wal.readAll().size();
    auto res4 = checker.checkAndHold(4, 2, 203, token);
    countAfter = wal.readAll().size();
    std::cout << "  Outcome: " << (res4 == RiskChecker::RequestOutcome::RejectedRateLimited ? "RejectedRateLimited" : "Other") << "\n";
    std::cout << "  WAL count before: " << countBefore << ", after: " << countAfter << "\n";
    if (res4 != RiskChecker::RequestOutcome::RejectedRateLimited || countBefore != countAfter) return false;
    
    return true;
}

int main() {
    runTest("RiskChecker test_rejection_paths", test_rejection_paths);
    return failCount == 0 ? 0 : 1;
}

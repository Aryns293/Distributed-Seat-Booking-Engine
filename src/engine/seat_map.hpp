#pragma once
#include <atomic>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace seatforge {

enum class SeatStatus : uint8_t { Free = 0, Held = 1, Booked = 2, Invalid = 3 };

struct SeatRecord {
  SeatStatus status;
  uint32_t holderId;
  uint32_t version; // only low 24 bits significant
};

uint64_t encodeSeat(const SeatRecord &r) noexcept;
SeatRecord decodeSeat(uint64_t packed) noexcept;

class SeatMap {
public:
  explicit SeatMap(size_t numSeats);

  SeatMap(const SeatMap &) = delete;
  SeatMap &operator=(const SeatMap &) = delete;

  bool tryHold(uint32_t seatId, uint32_t clientId, uint32_t &outHoldToken);
  bool release(uint32_t seatId, uint32_t clientId, uint32_t holdToken);
  bool confirm(uint32_t seatId, uint32_t clientId, uint32_t holdToken);

  SeatStatus getStatus(uint32_t seatId) const;
  size_t numSeats() const noexcept;

  SeatRecord getRecordForTest(uint32_t seatId) const;

  void forceSetForReplay(uint32_t seatId, const SeatRecord &record);

private:
  std::vector<std::atomic<uint64_t>> seats_;
};

} // namespace seatforge

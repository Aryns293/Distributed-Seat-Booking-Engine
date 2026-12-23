#pragma once
#include <cstdint>

namespace seatforge {

enum class MessageType : uint8_t {
    HoldRequest = 1,
    ReleaseRequest = 2,
    ConfirmRequest = 3,
    Response = 4
};

#pragma pack(push, 1)

struct HoldRequest {
    uint32_t seatId;
    uint32_t clientId;
    uint64_t requestId;
};

struct ReleaseRequest {
    uint32_t seatId;
    uint32_t clientId;
    uint32_t holdToken;
};

struct ConfirmRequest {
    uint32_t seatId;
    uint32_t clientId;
    uint32_t holdToken;
};

struct ResponseMessage {
    uint64_t requestId;
    uint8_t outcome; // 0=Success, 1=InvalidInput, 2=RateLimited, 3=Duplicate, 4=SeatUnavailable
    uint32_t holdToken;
};

union Payload {
    HoldRequest hold;
    ReleaseRequest release;
    ConfirmRequest confirm;
    ResponseMessage response;
};

struct WireMessage {
    MessageType type;
    Payload payload;
};

#pragma pack(pop)

static_assert(sizeof(WireMessage) == 1 + sizeof(Payload), "WireMessage packing failed");

}

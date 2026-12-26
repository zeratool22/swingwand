#pragma once
#include <cstdint>
#include <cstring>

// Wire format; see PROTOCOL.md. Little endian, as is every machine SteamVR runs on.
namespace wire {
constexpr uint32_t kMagic = 0x444E5753;
constexpr uint8_t kVersion = 1;
constexpr uint16_t kPhonePort = 28461;
enum Type : uint8_t { kPing = 1, kPong = 2, kState = 3, kHaptic = 4, kBye = 5 };
enum Button : uint8_t { kMenu = 1, kSystem = 2, kGrip = 4 };

#pragma pack(push, 1)
struct Header {
    uint32_t magic = kMagic;
    uint8_t version = kVersion;
    uint8_t type = 0;
    uint8_t hand = 0;
    uint8_t buttons = 0;
};
struct Ping {
    Header h;
    uint32_t seq = 0;
    uint32_t pad = 0;
    int64_t pcNs = 0;
};
struct Pong {
    Header h;
    uint32_t seq;
    uint32_t pad;
    int64_t pcNs, phoneRecvNs, phoneSendNs;
};
struct State {
    Header h;
    uint32_t seq;
    uint16_t recenter;
    uint8_t trigger, battery;
    int64_t sensorNs;
    float q[4]; // x, y, z, w
    float rate[3];
};
struct Haptic {
    Header h;
    uint16_t millis = 0;
    uint8_t amplitude = 0;
    uint8_t pad = 0;
};
#pragma pack(pop)
static_assert(sizeof(Header) == 8 && sizeof(Ping) == 24 && sizeof(Pong) == 40);
static_assert(sizeof(State) == 52 && sizeof(Haptic) == 12);

// Copies a packet out of a receive buffer if it is long enough.
template <class T>
bool read(const char* data, int size, T& out) {
    if (size < static_cast<int>(sizeof(T))) return false;
    std::memcpy(&out, data, sizeof(T));
    return true;
}
} // namespace wire

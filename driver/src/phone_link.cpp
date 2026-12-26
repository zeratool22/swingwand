#include "phone_link.h"

#include <iphlpapi.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace {
constexpr int64_t kSearchEveryNs = 1'000'000'000;
constexpr int64_t kPingEveryNs = 200'000'000;
constexpr int64_t kLostAfterNs = 1'000'000'000;

std::string name(const sockaddr_in& a) {
    char text[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &a.sin_addr, text, sizeof(text));
    return text;
}

std::vector<in_addr> broadcastAddresses() {
    ULONG size = 32 * 1024;
    std::vector<char> buffer(size);
    auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG result = GetAdaptersAddresses(AF_INET, flags, nullptr, list, &size);
    if (result == ERROR_BUFFER_OVERFLOW) {
        buffer.resize(size);
        list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        result = GetAdaptersAddresses(AF_INET, flags, nullptr, list, &size);
    }
    std::vector<in_addr> out;
    if (result != NO_ERROR) return out;
    for (auto* a = list; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            if (u->OnLinkPrefixLength == 0 || u->OnLinkPrefixLength > 30) continue;
            const uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr);
            in_addr broadcast;
            broadcast.s_addr = htonl(ip | (0xffffffffu >> u->OnLinkPrefixLength));
            out.push_back(broadcast);
        }
    }
    return out;
}
} // namespace

int64_t PhoneLink::now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool PhoneLink::start(const std::string& phoneAddress, uint16_t port, Callbacks callbacks) {
    callbacks_ = std::move(callbacks);
    address_ = phoneAddress;
    port_ = port;
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    wsaStarted_ = true;
    socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_ == INVALID_SOCKET) return false;
    BOOL yes = TRUE;
    setsockopt(socket_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char*>(&yes), sizeof(yes));
    sockaddr_in any{};
    any.sin_family = AF_INET;
    if (bind(socket_, reinterpret_cast<sockaddr*>(&any), sizeof(any)) != 0) return false;
    // Without this a phone that closed its port makes recvfrom fail with WSAECONNRESET.
    BOOL off = FALSE;
    DWORD ignored = 0;
    WSAIoctl(socket_, _WSAIOW(IOC_VENDOR, 12), &off, sizeof(off), nullptr, 0, &ignored, nullptr, nullptr);
    running_ = true;
    thread_ = std::thread(&PhoneLink::run, this);
    SetThreadPriority(thread_.native_handle(), THREAD_PRIORITY_HIGHEST);
    return true;
}

void PhoneLink::stop() {
    running_ = false;
    if (thread_.joinable()) thread_.join();
    if (socket_ != INVALID_SOCKET) closesocket(socket_);
    socket_ = INVALID_SOCKET;
    if (wsaStarted_) WSACleanup();
    wsaStarted_ = false;
}

void PhoneLink::run() {
    int64_t nextSearch = 0;
    int64_t nextPing = 0;
    while (running_) {
        const int64_t t = now();
        if (t >= nextSearch) {
            nextSearch = t + kSearchEveryNs;
            search();
        }
        if (t >= nextPing) {
            nextPing = t + kPingEveryNs;
            for (Phone& p : phones_) {
                if (!p.active) continue;
                if (t - p.lastStateNs > kLostAfterNs) {
                    lose(p, "no data");
                } else {
                    sendPing(p.address);
                }
            }
        }
        fd_set set;
        FD_ZERO(&set);
        FD_SET(socket_, &set);
        timeval wait{0, 20'000};
        if (select(0, &set, nullptr, nullptr, &wait) > 0) receive();
    }
}

void PhoneLink::search() {
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port_);
    if (!address_.empty()) {
        if (inet_pton(AF_INET, address_.c_str(), &to.sin_addr) == 1) sendPing(to);
        return;
    }
    for (const in_addr& a : broadcastAddresses()) {
        to.sin_addr = a;
        sendPing(to);
    }
}

void PhoneLink::sendPing(const sockaddr_in& to) {
    wire::Ping ping;
    ping.h.type = wire::kPing;
    ping.seq = pingSeq_++;
    ping.pcNs = now();
    sendto(socket_, reinterpret_cast<const char*>(&ping), sizeof(ping), 0,
           reinterpret_cast<const sockaddr*>(&to), sizeof(to));
}

PhoneLink::Phone* PhoneLink::find(const sockaddr_in& from) {
    for (Phone& p : phones_) {
        if (p.active && p.address.sin_addr.s_addr == from.sin_addr.s_addr && p.address.sin_port == from.sin_port) {
            return &p;
        }
    }
    return nullptr;
}

void PhoneLink::receive() {
    char data[256];
    sockaddr_in from{};
    int fromSize = sizeof(from);
    const int size = recvfrom(socket_, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&from), &fromSize);
    const int64_t t = now();
    wire::Header h;
    if (size < 0 || !wire::read(data, size, h) || h.magic != wire::kMagic || h.version != wire::kVersion) return;
    if (h.hand > 1) return;
    Phone* phone = find(from);

    if (h.type == wire::kPong) {
        wire::Pong pong;
        if (!wire::read(data, size, pong) || pong.pcNs > t || t - pong.pcNs > 2'000'000'000) return;
        if (!phone) {
            for (Phone& p : phones_) {
                if (!p.active) phone = &p;
            }
            if (!phone) return;
            {
                std::lock_guard lock(mutex_);
                *phone = Phone{};
                phone->active = true;
                phone->address = from;
                phone->wanted = h.hand;
                phone->since = phone->lastStateNs = t;
            }
            assignHands();
            if (callbacks_.log) {
                callbacks_.log("phone connected: " + name(from) + (phone->hand ? " (right hand)" : " (left hand)"));
            }
        }
        phone->clock.add(pong.pcNs, pong.phoneRecvNs, pong.phoneSendNs, t);
    } else if (h.type == wire::kState && phone) {
        wire::State s;
        if (!wire::read(data, size, s)) return;
        if (phone->hasSeq && static_cast<int32_t>(s.seq - phone->lastSeq) <= 0) return; // Late or repeated.
        const uint32_t missed = phone->hasSeq ? s.seq - phone->lastSeq - 1 : 0;
        phone->lastSeq = s.seq;
        phone->hasSeq = true;
        phone->lastStateNs = t;
        if (phone->wanted != h.hand) {
            phone->wanted = h.hand;
            assignHands();
        }
        s.h.hand = static_cast<uint8_t>(phone->hand);
        const double age = phone->clock.ready() ? (t - phone->clock.toPc(s.sensorNs)) / 1e9 : 0;
        addStats(*phone, t, missed, age);
        if (callbacks_.onState) callbacks_.onState(s, std::clamp(age, 0.0, 0.1));
    } else if (h.type == wire::kBye && phone) {
        lose(*phone, "app closed");
    }
}

// The phone that connected first plays the hand chosen on it. A second phone set to the same hand
// plays the other one, so two phones never fight over one controller.
void PhoneLink::assignHands() {
    Phone* first = nullptr;
    Phone* second = nullptr;
    for (Phone& p : phones_) {
        if (!p.active) continue;
        if (!first) {
            first = &p;
        } else if (p.since < first->since) {
            second = first;
            first = &p;
        } else {
            second = &p;
        }
    }
    bool released[2] = {};
    {
        std::lock_guard lock(mutex_);
        for (Phone* p : {first, second}) {
            if (!p) continue;
            const int hand = p == second && p->wanted == first->hand ? 1 - first->hand : p->wanted;
            if (p->hand != hand && p->hand >= 0) released[p->hand] = true;
            p->hand = hand;
        }
    }
    for (int hand = 0; hand < 2; hand++) {
        if (released[hand] && callbacks_.onLost) callbacks_.onLost(hand);
    }
}

void PhoneLink::addStats(Phone& p, int64_t t, uint32_t missed, double age) {
    if (p.statsFrom == 0) p.statsFrom = t;
    p.received++;
    p.missed += missed;
    p.ageSum += age;
    p.ageMax = std::max(p.ageMax, age);
    const double seconds = (t - p.statsFrom) / 1e9;
    if (seconds < 10) return;
    char text[160];
    std::snprintf(text, sizeof(text), "%s hand: %.0f states/s, %u missed, sensor age mean %.1f max %.1f ms, clock error under %.1f ms",
                  p.hand ? "right" : "left", p.received / seconds, p.missed, p.ageSum / p.received * 1000,
                  p.ageMax * 1000, p.clock.bestDelay() / 2e6);
    if (callbacks_.log) callbacks_.log(text);
    p.statsFrom = t;
    p.received = p.missed = 0;
    p.ageSum = p.ageMax = 0;
}

void PhoneLink::lose(Phone& phone, const char* why) {
    {
        std::lock_guard lock(mutex_);
        phone.active = false;
    }
    if (callbacks_.log) callbacks_.log("phone lost: " + name(phone.address) + " (" + why + ")");
    if (callbacks_.onLost) callbacks_.onLost(phone.hand);
    assignHands();
}

void PhoneLink::haptic(int hand, int millis, int amplitude) {
    wire::Haptic packet;
    packet.h.type = wire::kHaptic;
    packet.millis = static_cast<uint16_t>(std::clamp(millis, 1, 1000));
    packet.amplitude = static_cast<uint8_t>(std::clamp(amplitude, 1, 255));
    std::lock_guard lock(mutex_);
    for (const Phone& p : phones_) {
        if (p.active && p.hand == hand) {
            sendto(socket_, reinterpret_cast<const char*>(&packet), sizeof(packet), 0,
                   reinterpret_cast<const sockaddr*>(&p.address), sizeof(p.address));
        }
    }
}

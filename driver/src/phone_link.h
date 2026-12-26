#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>

#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "clock_sync.h"
#include "protocol.h"

// Finds phones on the local network and receives their controller states on its own thread.
class PhoneLink {
public:
    struct Callbacks {
        // ageSeconds is how old the sensor sample is on arrival.
        std::function<void(const wire::State&, double ageSeconds)> onState;
        std::function<void(int hand)> onLost;
        std::function<void(const std::string&)> log;
    };

    ~PhoneLink() { stop(); }

    // An empty address searches every local network by broadcast.
    bool start(const std::string& phoneAddress, uint16_t port, Callbacks callbacks);
    void stop();
    void haptic(int hand, int millis, int amplitude);

    static int64_t now();

private:
    struct Phone {
        bool active = false;
        sockaddr_in address{};
        ClockSync clock;
        uint32_t lastSeq = 0;
        bool hasSeq = false;
        int64_t lastStateNs = 0;
        int wanted = 1; // The hand chosen on the phone.
        int hand = -1;  // The hand it plays; see assignHands().
        int64_t since = 0;
        // Link quality since statsFrom, logged every ten seconds.
        int64_t statsFrom = 0;
        uint32_t received = 0, missed = 0;
        double ageSum = 0, ageMax = 0;
    };

    void run();
    void receive();
    void search();
    void sendPing(const sockaddr_in& to);
    void addStats(Phone& phone, int64_t now, uint32_t missed, double age);
    void assignHands();
    void lose(Phone& phone, const char* why);
    Phone* find(const sockaddr_in& from);

    Callbacks callbacks_;
    std::string address_;
    uint16_t port_ = wire::kPhonePort;
    SOCKET socket_ = INVALID_SOCKET;
    bool wsaStarted_ = false;
    std::atomic<bool> running_{false};
    std::thread thread_;
    std::mutex mutex_; // Guards phones_ against haptic(), which other threads call.
    std::array<Phone, 2> phones_;
    uint32_t pingSeq_ = 0;
};

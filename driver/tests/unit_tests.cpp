// Arm model, clock sync and the network link against a fake phone on loopback.
#include <chrono>
#include <cstdio>

#include "../src/arm_model.h"
#include "../src/phone_link.h"

static int failures = 0;

static void check(bool ok, const char* what, int line) {
    if (ok) return;
    failures++;
    std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) check((x), #x, __LINE__)

static bool isNear(Vec3 a, Vec3 b, double tolerance = 1e-6) {
    const Vec3 d = a - b;
    return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) <= tolerance;
}

static Quat axis(double x, double y, double z, double angle) {
    const double s = std::sin(angle / 2);
    return {std::cos(angle / 2), x * s, y * s, z * s};
}

static void armModel() {
    ArmModel m;
    const Vec3 forward{0, 0, -1};
    // Lying flat with the screen up, turned to an arbitrary heading: recentering makes that forward.
    const Quat flat = axis(0, 0, 1, 2.1);
    m.recenter(flat);
    WandPose p = m.pose(flat, {}, true);
    CHECK(isNear(rotate(p.rotation, forward), forward));
    CHECK(isNear(rotate(p.rotation, {0, 1, 0}), {0, 1, 0}));
    CHECK(isNear(p.position, {0.18, 1.05, -0.35 - ArmModel::kGripToOrigin}));
    CHECK(m.pose(flat, {}, false).position.x < 0);

    // Raising the top edge raises the saber tip and the hand.
    const Quat up = flat * axis(1, 0, 0, 0.5);
    p = m.pose(up, {}, true);
    CHECK(isNear(rotate(p.rotation, forward), {0, std::sin(0.5), -std::cos(0.5)}));
    CHECK(p.position.y > 1.05 + 0.2);
    // Turning left (counterclockwise from above) points the saber to the left.
    p = m.pose(axis(0, 0, 1, 0.5) * flat, {}, true);
    CHECK(isNear(rotate(p.rotation, forward), {-std::sin(0.5), 0, -std::cos(0.5)}));
    CHECK(p.position.x < 0.18);
    // Rolling the phone clockwise as seen by the player rolls the saber clockwise.
    p = m.pose(flat * axis(0, 1, 0, 0.5), {}, true);
    CHECK(rotate(p.rotation, {0, 1, 0}).x > 0.4);

    // Velocities must be the derivative of the pose, or prediction would throw the saber off.
    m.settings.pitchOffset = 0.3;
    const Vec3 rate{3, -2, 1.5};
    const double n = std::sqrt(rate.x * rate.x + rate.y * rate.y + rate.z * rate.z);
    const double dt = 1e-5;
    const Quat a = axis(0.6, 0, 0.8, 1.1);
    const Quat b = a * axis(rate.x / n, rate.y / n, rate.z / n, n * dt);
    const WandPose pa = m.pose(a, rate, true), pb = m.pose(b, rate, true);
    CHECK(isNear((pb.position - pa.position) * (1 / dt), pa.velocity, 1e-3));
    const Quat d = pb.rotation * conj(pa.rotation);
    CHECK(isNear(Vec3{d.x, d.y, d.z} * (2 / dt), pa.angularVelocity, 1e-3));

    // Held upright there is no heading in the top edge; the result must still be level and finite.
    ArmModel upright;
    const Quat vertical = axis(1, 0, 0, 1.5707963);
    upright.recenter(vertical);
    CHECK(isNear(rotate(upright.pose(vertical * axis(1, 0, 0, -1.5707963), {}, true).rotation, forward), forward, 1e-3));
}

static void clockSync() {
    ClockSync c;
    const int64_t ahead = 7'000'000'000'000;
    for (int i = 0; i < 50; i++) {
        const int64_t send = i * 200'000'000LL;
        const int64_t queue = i % 7 == 3 ? 0 : 9'000'000; // Mostly slow on the way back.
        const int64_t recv = send + 2'000'000 + ahead;
        c.add(send, recv, recv + 1000, recv + 1000 - ahead + 2'000'000 + queue);
    }
    CHECK(std::llabs(c.toPc(ahead + 123) - 123) < 1000);
}

static void link() {
    PhoneLink pc;
    std::mutex m;
    std::vector<wire::State> states;
    std::vector<double> ages;
    std::vector<int> lost;
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    SOCKET phone = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in local{};
    local.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &local.sin_addr);
    bind(phone, reinterpret_cast<sockaddr*>(&local), sizeof(local));
    int length = sizeof(local);
    getsockname(phone, reinterpret_cast<sockaddr*>(&local), &length);
    DWORD timeout = 3000;
    setsockopt(phone, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&timeout), sizeof(timeout));

    PhoneLink::Callbacks callbacks;
    callbacks.onState = [&](const wire::State& s, double age) {
        std::lock_guard lock(m);
        states.push_back(s);
        ages.push_back(age);
    };
    callbacks.onLost = [&](int hand) {
        std::lock_guard lock(m);
        lost.push_back(hand);
    };
    CHECK(pc.start("127.0.0.1", ntohs(local.sin_port), callbacks));

    const int64_t ahead = 5'000'000'000;
    char buffer[64];
    sockaddr_in from{};
    int fromLength = sizeof(from);
    const int size = recvfrom(phone, buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&from), &fromLength);
    wire::Ping ping;
    CHECK(wire::read(buffer, size, ping) && ping.h.type == wire::kPing);
    auto send = [&](const auto& packet) {
        sendto(phone, reinterpret_cast<const char*>(&packet), sizeof(packet), 0, reinterpret_cast<sockaddr*>(&from),
               fromLength);
    };
    wire::State s{};
    s.h.type = wire::kState;
    s.h.hand = 1;
    s.seq = 1;
    send(s); // Before the handshake: must be ignored.
    wire::Pong pong{};
    pong.h.type = wire::kPong;
    pong.h.hand = 1;
    pong.pcNs = ping.pcNs;
    pong.phoneRecvNs = pong.phoneSendNs = PhoneLink::now() + ahead;
    send(pong);
    for (uint32_t seq : {10u, 12u, 11u, 12u, 13u}) {
        s.seq = seq;
        s.sensorNs = PhoneLink::now() + ahead - 8'000'000;
        send(s);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    {
        std::lock_guard lock(m);
        CHECK(states.size() == 3); // Late and repeated packets are dropped.
        for (double a : ages) CHECK(a > 0.006 && a < 0.015);
    }
    pc.haptic(1, 25, 200);
    bool buzzed = false;
    for (int i = 0; i < 20 && !buzzed; i++) {
        const int got = recvfrom(phone, buffer, sizeof(buffer), 0, nullptr, nullptr);
        wire::Haptic h;
        buzzed = wire::read(buffer, got, h) && h.h.type == wire::kHaptic && h.millis == 25 && h.amplitude == 200;
    }
    CHECK(buzzed);
    std::this_thread::sleep_for(std::chrono::milliseconds(1400)); // Silence counts as a lost phone.
    pc.stop();
    CHECK(lost.size() == 1 && lost[0] == 1);
    closesocket(phone);
    WSACleanup();
}

// Two phones answer one ping from different ports, both set to the right hand.
static void twoPhones() {
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    SOCKET phones[2];
    sockaddr_in first{};
    for (int i = 0; i < 2; i++) {
        phones[i] = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        bind(phones[i], reinterpret_cast<sockaddr*>(&a), sizeof(a));
        int length = sizeof(a);
        getsockname(phones[i], reinterpret_cast<sockaddr*>(&a), &length);
        if (i == 0) first = a;
    }
    std::mutex m;
    int lastHand[2] = {-1, -1}; // By phone, told apart by the battery field.
    PhoneLink pc;
    PhoneLink::Callbacks callbacks;
    callbacks.onState = [&](const wire::State& s, double) {
        std::lock_guard lock(m);
        lastHand[s.battery] = s.h.hand;
    };
    CHECK(pc.start("127.0.0.1", ntohs(first.sin_port), callbacks));
    char buffer[64];
    sockaddr_in from{};
    int fromLength = sizeof(from);
    const int size = recvfrom(phones[0], buffer, sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&from), &fromLength);
    wire::Ping ping;
    CHECK(wire::read(buffer, size, ping));
    uint32_t seq = 0;
    auto send = [&](int phone, auto packet) {
        sendto(phones[phone], reinterpret_cast<const char*>(&packet), sizeof(packet), 0,
               reinterpret_cast<sockaddr*>(&from), fromLength);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    };
    auto state = [&](int phone, int hand) {
        wire::State s{};
        s.h.type = wire::kState;
        s.h.hand = static_cast<uint8_t>(hand);
        s.battery = static_cast<uint8_t>(phone);
        s.seq = ++seq;
        send(phone, s);
    };
    auto hands = [&](int a, int b) {
        std::lock_guard lock(m);
        return lastHand[0] == a && lastHand[1] == b;
    };
    wire::Pong pong{};
    pong.h.type = wire::kPong;
    pong.h.hand = 1;
    pong.pcNs = ping.pcNs;
    for (int phone : {0, 1}) send(phone, pong);
    state(0, 1), state(1, 1);
    CHECK(hands(1, 0)); // The second phone takes the free hand.
    state(1, 0), state(0, 1);
    CHECK(hands(1, 0)); // Choosing that hand on the phone changes nothing.
    state(0, 0), state(1, 0);
    CHECK(hands(0, 1)); // The first phone moves over and the second makes room.
    wire::Header bye;
    bye.type = wire::kBye;
    send(0, bye);
    state(1, 0);
    CHECK(hands(0, 0)); // Alone again, the remaining phone plays the hand chosen on it.
    pc.stop();
    for (SOCKET s : phones) closesocket(s);
    WSACleanup();
}

int main() {
    armModel();
    twoPhones();
    clockSync();
    link();
    std::printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures != 0;
}

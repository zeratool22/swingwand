#pragma once
#include <cstdint>
#include <deque>

// Maps the phone's clock to ours from ping round trips. The quickest round trip of the last few
// seconds queued the least, so its midpoint is the best estimate.
class ClockSync {
public:
    void add(int64_t pcSend, int64_t phoneRecv, int64_t phoneSend, int64_t pcRecv) {
        const int64_t delay = (pcRecv - pcSend) - (phoneSend - phoneRecv);
        if (delay < 0) return;
        samples_.push_back({pcRecv, delay, ((phoneRecv - pcSend) + (phoneSend - pcRecv)) / 2});
        while (pcRecv - samples_.front().at > 5'000'000'000) samples_.pop_front();
        const Sample* best = &samples_.front();
        for (const Sample& s : samples_) {
            if (s.delay <= best->delay) best = &s;
        }
        offset_ = best->offset;
        delay_ = best->delay;
    }

    bool ready() const { return !samples_.empty(); }
    int64_t toPc(int64_t phoneNs) const { return phoneNs - offset_; }
    int64_t bestDelay() const { return delay_; }
    void reset() { samples_.clear(); }

private:
    struct Sample {
        int64_t at, delay, offset;
    };
    std::deque<Sample> samples_;
    int64_t offset_ = 0;
    int64_t delay_ = 0;
};

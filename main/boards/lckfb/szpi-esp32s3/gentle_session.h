#pragma once

#include <cstdint>

// Shared rest timing for the gentle toddler toys. There is no score, countdown
// or failure. After about three minutes the rest page opens so the microphone
// can recover. A parent holds the restart control for 1.5 seconds.
class GentleSession {
public:
    static constexpr uint32_t kLimitMs = 180000;
    static constexpr uint32_t kParentHoldMs = 1500;

    void Start(uint32_t now) {
        started_ = now;
        resting_ = false;
        open_ = true;
    }
    void Close() {
        open_ = false;
        resting_ = false;
    }
    bool Tick(uint32_t now) {
        if (!open_ || resting_) {
            return false;
        }
        if (uint32_t(now - started_) >= kLimitMs) {
            resting_ = true;
            return true;
        }
        return false;
    }
    void Restart(uint32_t now) { Start(now); }
    bool open() const { return open_; }
    bool resting() const { return resting_; }

private:
    uint32_t started_ = 0;
    bool open_ = false;
    bool resting_ = false;
};

#pragma once

#include <cstdint>

#include "accel_source.h"
#include "dot_tilt.h"

// Reuses the dot game's QMI8658 axis handling: lock a short neutral pose, then
// map later gravity samples relative to that pose. A missing chip stays quiet.
class TiltTracker {
public:
    void Reset() {
        samples_ = 0;
        sum_x_ = sum_y_ = sum_z_ = 0;
        origin_x_ = origin_y_ = origin_z_ = 0;
        failures_ = 0;
        ready_ = false;
    }

    bool Read(AccelSource* accel, int& pull_x_mg, int& pull_y_mg) {
        pull_x_mg = pull_y_mg = 0;
        if (accel == nullptr || !accel->available() || failures_ >= 8) {
            return false;
        }
        int16_t ax = 0;
        int16_t ay = 0;
        int16_t az = 0;
        if (!accel->ReadAccel(ax, ay, az)) {
            ++failures_;
            return false;
        }
        failures_ = 0;
        if (samples_ < 4 && !DotRoll::IsGravitySample(ax, ay, az)) {
            samples_ = 0;
            sum_x_ = sum_y_ = sum_z_ = 0;
            ready_ = false;
            return true;
        }
        if (samples_ < 4) {
            sum_x_ += ax;
            sum_y_ += ay;
            sum_z_ += az;
            if (++samples_ == 4) {
                origin_x_ = int16_t(sum_x_ / 4);
                origin_y_ = int16_t(sum_y_ / 4);
                origin_z_ = int16_t(sum_z_ / 4);
                ready_ = true;
            }
            return true;
        }
        DotRoll::MapRelative(ax, ay, az, origin_x_, origin_y_, origin_z_, pull_x_mg, pull_y_mg);
        return true;
    }

    bool ready() const { return ready_; }

private:
    int samples_ = 0;
    int failures_ = 0;
    int32_t sum_x_ = 0;
    int32_t sum_y_ = 0;
    int32_t sum_z_ = 0;
    int16_t origin_x_ = 0;
    int16_t origin_y_ = 0;
    int16_t origin_z_ = 0;
    bool ready_ = false;
};

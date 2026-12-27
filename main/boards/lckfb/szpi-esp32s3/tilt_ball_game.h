#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>
#include <atomic>
#include <cstdint>
#include "accel_source.h"
#include "display.h"
#include "gentle_session.h"
#include "tilt_tracker.h"

// Open-table rolling ball. Tilt uses the existing QMI8658 mapping. Without an
// IMU, a tap nudges the ball toward the finger. Stars sparkle and move on hit.
class TiltBallGame {
public:
    static constexpr int kStars = 3;
    TiltBallGame(Display* display, AccelSource* accel);
    TiltBallGame(const TiltBallGame&) = delete;
    TiltBallGame& operator=(const TiltBallGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }
    int ball_x() const { return int(x_ + 0.5f); }
    int ball_y() const { return int(y_ + 0.5f); }

private:
    Display* display_;
    AccelSource* accel_;
    GentleSession session_;
    TiltTracker tilt_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* ball_ = nullptr;
    lv_obj_t* stars_[kStars] = {};
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    float x_ = 132;
    float y_ = 100;
    float vx_ = 0;
    float vy_ = 0;
    int star_x_[kStars] = {};
    int star_y_[kStars] = {};
    uint32_t sparkle_until_[kStars] = {};
    uint32_t rng_ = 1;
    uint32_t last_ms_ = 0;
    bool imu_live_ = false;
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t generation_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void PlaceStars();
    void MoveStar(int index);
    void Nudge(int tx, int ty);
    void ShowRest(bool rest);
    uint32_t NextRand();
    static void Event(lv_event_t* event);
};
#endif

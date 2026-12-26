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

// Soft drifting bubbles. A tap pops one bubble; empty space only ripples.
// Tilt uses the same QMI8658 mapping as the dot game when the chip is present.
class BubbleGame {
public:
    static constexpr int kBubbles = 5;
    BubbleGame(Display* display, AccelSource* accel);
    BubbleGame(const BubbleGame&) = delete;
    BubbleGame& operator=(const BubbleGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }

private:
    struct Bubble {
        float x = 0;
        float y = 0;
        float vx = 0;
        float vy = 0;
        float size = 56;
        uint32_t color = 0;
        bool alive = false;
        uint32_t respawn_at = 0;
        int drawn_x = -1;
        int drawn_y = -1;
    };

    Display* display_;
    AccelSource* accel_;
    GentleSession session_;
    TiltTracker tilt_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* bubbles_[kBubbles] = {};
    lv_obj_t* ripple_ = nullptr;
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    Bubble body_[kBubbles] = {};
    uint32_t rng_ = 1;
    uint32_t last_ms_ = 0;
    uint32_t generation_ = 0;
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t ripple_until_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void Spawn(int index, uint32_t now);
    void ShowBubble(int index);
    void Pop(int index, uint32_t now);
    void Ripple(int x, int y, int size, uint32_t now);
    void ShowRest(bool rest);
    uint32_t NextRand();
    static void Event(lv_event_t* event);
};
#endif

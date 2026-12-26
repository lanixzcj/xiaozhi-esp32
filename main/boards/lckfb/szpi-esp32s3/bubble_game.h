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

// Soap-bubble sprites are precomposited once. Movement only updates position
// when the integer pixel changes, so the SPI partial buffer stays local.
class BubbleGame {
public:
    static constexpr int kBubbles = 5;
    static constexpr int kDrops = 7;
    static constexpr int kSprite = 76;
    BubbleGame(Display* display, AccelSource* accel);
    BubbleGame(const BubbleGame&) = delete;
    BubbleGame& operator=(const BubbleGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }

private:
    enum class Phase { Drift, Swell, Burst };

    struct Bubble {
        float x = 0;
        float y = 0;
        float vx = 0;
        float vy = 0;
        float size = 56;
        uint32_t color = 0;
        bool alive = false;
        Phase phase = Phase::Drift;
        uint32_t phase_at = 0;
        uint32_t respawn_at = 0;
        int drawn_x = -1;
        int drawn_y = -1;
        int drawn_size = 0;
    };

    Display* display_;
    AccelSource* accel_;
    GentleSession session_;
    TiltTracker tilt_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* bubbles_[kBubbles] = {};
    lv_obj_t* drops_[kDrops] = {};
    lv_obj_t* ring_ = nullptr;
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    uint8_t* sprite_[kBubbles] = {};
    lv_image_dsc_t image_[kBubbles] = {};
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    Bubble body_[kBubbles] = {};
    float drop_x_[kDrops] = {};
    float drop_y_[kDrops] = {};
    float drop_vx_[kDrops] = {};
    float drop_vy_[kDrops] = {};
    int drop_drawn_x_[kDrops] = {};
    int drop_drawn_y_[kDrops] = {};
    int burst_ = -1;
    float ring_x_ = 0;
    float ring_y_ = 0;
    int ring_drawn_ = 0;
    uint32_t rng_ = 1;
    uint32_t last_ms_ = 0;
    uint32_t generation_ = 0;
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t empty_ripple_until_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void Spawn(int index, uint32_t now);
    void PaintSprite(int index, int size);
    void ShowBubble(int index);
    void Pop(int index, uint32_t now);
    void BeginBurst(int index, uint32_t now);
    void StepBurst(uint32_t now);
    void HideBurst();
    void ShowRest(bool rest);
    uint32_t NextRand();
    static void Event(lv_event_t* event);
};
#endif

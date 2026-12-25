#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>
#include <atomic>
#include <cstdint>
#include "display.h"
#include "gentle_session.h"

// Six large pentatonic bars. Any toddler tap stays consonant.
class XylophoneGame {
public:
    static constexpr int kBars = 6;
    explicit XylophoneGame(Display* display);
    XylophoneGame(const XylophoneGame&) = delete;
    XylophoneGame& operator=(const XylophoneGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }

private:
    Display* display_;
    GentleSession session_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* bars_[kBars] = {};
    lv_obj_t* ripple_ = nullptr;
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t generation_ = 0;
    uint32_t ripple_until_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void Strike(int index);
    void ShowRest(bool rest);
    static void Event(lv_event_t* event);
};
#endif

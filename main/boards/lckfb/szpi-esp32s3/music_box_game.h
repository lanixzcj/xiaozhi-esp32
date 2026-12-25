#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>
#include <atomic>
#include <cstdint>
#include "display.h"
#include "gentle_session.h"

// Four public-domain nursery-rhyme cards. A tap plays a short music-box phrase
// and a gentle beat pulse. There is no score or timer on the play page.
class MusicBoxGame {
public:
    static constexpr int kSongs = 4;
    explicit MusicBoxGame(Display* display);
    MusicBoxGame(const MusicBoxGame&) = delete;
    MusicBoxGame& operator=(const MusicBoxGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }
    int playing() const { return playing_; }

private:
    Display* display_;
    GentleSession session_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* cards_[kSongs] = {};
    lv_obj_t* beat_ = nullptr;
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    int playing_ = -1;
    uint32_t beat_ms_ = 0;
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t generation_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void Play(int index);
    void Pulse();
    void ShowRest(bool rest);
    static void Event(lv_event_t* event);
};
#endif

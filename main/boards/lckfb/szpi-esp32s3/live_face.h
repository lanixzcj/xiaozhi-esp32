#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>

#include <atomic>
#include <cstdint>
#include <functional>

#include "accel_source.h"
#include "display.h"
#include "live_face_logic.h"
#include "shake_detector.h"
#include "tilt_tracker.h"

// Classic yellow XiaoZhi emoji face for the 320x240 lichuang chat screen.
// Pre-rendered sprites move only when integer pixels change. Mini-games pause IMU polling.
class LiveFace {
public:
    LiveFace(Display* display, AccelSource* accel, std::function<bool()> home_busy);
    void Initialize();
    void OnSpokenText(const char* role, const char* text);
    void RequestPeekaboo();
    bool IsActive() const { return ready_; }
    LiveFaceLogic::PeekState peek_state() const { return peek_.state(); }

    // Host checker helpers. Firmware uses the same paint path.
    void DebugTap(int x, int y);
    void DebugShake();
    void DebugSetLean(int lean_x, int lean_y);
    void DebugTick(uint32_t now);
    void DebugShowIdle();

private:
    enum class Mood { Idle, Blink, Look, Pet, Nose, Tickle, Dizzy, Hide, Reveal };

    struct Sprite {
        uint8_t* pixels = nullptr;
        lv_image_dsc_t image{};
        int w = 0;
        int h = 0;
    };

    Display* display_;
    AccelSource* accel_;
    std::function<bool()> home_busy_;
    TiltTracker tilt_;
    ShakeDetector shake_;
    LiveFaceLogic::Peekaboo peek_;
    LiveFaceLogic::KeywordGate keywords_;

    lv_obj_t* hit_ = nullptr;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* head_ = nullptr;
    lv_obj_t* eye_[2] = {};
    lv_obj_t* blush_[2] = {};
    lv_obj_t* nose_ = nullptr;
    lv_obj_t* mouth_ = nullptr;
    lv_obj_t* spark_[4] = {};
    lv_obj_t* paw_[2] = {};
    lv_obj_t* heart_ = nullptr;
    lv_obj_t* puff_ = nullptr;

    Sprite head_sprite_;
    Sprite eye_idle_;
    Sprite eye_big_;
    Sprite eye_blink_;
    Sprite eye_happy_[2];
    Sprite eye_sneeze_[2];
    Sprite eye_swirl_;
    Sprite blush_soft_;
    Sprite blush_bright_;
    Sprite nose_sprite_;
    Sprite mouth_smile_;
    Sprite mouth_happy_;
    Sprite mouth_open_;
    Sprite mouth_sneeze_;
    Sprite mouth_wavy_;
    Sprite mouth_hide_;
    Sprite paw_sprite_[2];
    Sprite star_sprite_;
    Sprite heart_sprite_;
    Sprite puff_sprite_;

    std::atomic<bool> poll_pending_{false};
    bool ready_ = false;
    bool shown_ = false;
    Mood mood_ = Mood::Idle;
    uint32_t mood_until_ = 0;
    uint32_t next_blink_ms_ = 0;
    uint32_t last_touch_ms_ = 0;
    uint32_t last_ms_ = 0;
    int look_x_ = 0;
    int look_y_ = 0;
    int lean_x_ = 0;
    int lean_y_ = 0;
    int drawn_look_x_ = 99;
    int drawn_look_y_ = 99;
    int drawn_lean_x_ = 99;
    int drawn_lean_y_ = 99;
    Mood drawn_mood_ = Mood::Idle;
    bool paint_dirty_ = true;

    bool HomeBusy() const;
    void SetHomeVisible(bool visible);
    void HideStockFace();
    void RaiseToyButton();
    void Poll();
    void Tick(uint32_t now);
    void HandleTap(int x, int y, uint32_t now);
    void HandleSpeech(const char* text, uint32_t now);
    void StartMood(Mood mood, uint32_t now, uint32_t hold_ms);
    void StartPeekHide(uint32_t now);
    void StartPeekReveal(uint32_t now);
    void PlayCue(int cue);
    void BuildSprites();
    void Paint();
    void Place(lv_obj_t* obj, int x, int y);
    void Show(lv_obj_t* obj, bool visible);
    void SetSprite(lv_obj_t* obj, const Sprite& sprite);
    static void Event(lv_event_t* event);
};
#endif

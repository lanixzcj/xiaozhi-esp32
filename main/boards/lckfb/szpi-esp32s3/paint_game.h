#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>
#include <atomic>
#include <cstdint>
#include "display.h"
#include "gentle_session.h"

// Finger painting with a few large color swatches. Clearing needs a parent
// long-press so an ordinary toddler tap cannot wipe the page.
class PaintGame {
public:
    static constexpr int kColors = 5;
    static constexpr int kCanvasW = 320;
    static constexpr int kCanvasH = 156;
    static constexpr uint32_t kClearHoldMs = 1500;

    explicit PaintGame(Display* display);
    PaintGame(const PaintGame&) = delete;
    PaintGame& operator=(const PaintGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }
    bool HasInk() const { return has_ink_; }

private:
    Display* display_;
    GentleSession session_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* canvas_ = nullptr;
    lv_obj_t* swatches_[kColors] = {};
    lv_obj_t* clear_ = nullptr;
    lv_obj_t* back_ = nullptr;
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    uint16_t* pixels_ = nullptr;
    uint32_t stride_ = 0;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    int color_ = 0;
    bool drawing_ = false;
    bool has_ink_ = false;
    lv_point_t last_{};
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    bool clear_pressed_ = false;
    uint32_t clear_pressed_at_ = 0;
    uint32_t generation_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void ClearCanvas();
    void SelectColor(int index);
    void Stroke(lv_point_t point, bool start);
    void Stamp(int x, int y);
    void ShowRest(bool rest);
    static void Event(lv_event_t* event);
};
#endif

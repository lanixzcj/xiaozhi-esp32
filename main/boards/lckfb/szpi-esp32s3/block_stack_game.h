#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>

#include <atomic>
#include <cstdint>

#include "display.h"
#include "gentle_session.h"

// Big colorful blocks a toddler can tap or drag onto a soft tower.
class BlockStackGame {
public:
    static constexpr int kBlocks = 5;

    explicit BlockStackGame(Display* display);
    BlockStackGame(const BlockStackGame&) = delete;
    BlockStackGame& operator=(const BlockStackGame&) = delete;
    void Initialize();
    void RequestEnter();
    void RequestExit();
    bool IsVisible() const { return visible_.load(); }
    int stacked() const { return stacked_; }

    void DebugEnter();
    void DebugPlace(int index, int offset);
    void DebugWobble(uint32_t elapsed_ms);

private:
    struct Sprite {
        uint8_t* pixels = nullptr;
        lv_image_dsc_t image{};
        int w = 0;
        int h = 0;
    };

    Display* display_;
    GentleSession session_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* ground_ = nullptr;
    lv_obj_t* blocks_[kBlocks] = {};
    lv_obj_t* rest_ = nullptr;
    lv_obj_t* restart_ = nullptr;
    lv_obj_t* back_ = nullptr;
    Sprite sprites_[kBlocks];
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    int tray_x_[kBlocks] = {};
    int tray_y_[kBlocks] = {};
    int stack_[kBlocks] = {};
    int stacked_ = 0;
    int drag_ = -1;
    int drag_dx_ = 0;
    int drag_dy_ = 0;
    int wobble_offset_ = 0;
    uint32_t wobble_started_ = 0;
    bool pressed_ = false;
    uint32_t pressed_at_ = 0;
    uint32_t generation_ = 0;

    void UpdateEntryPosition();
    void Enter();
    void Exit();
    void Poll();
    void Restart();
    void ResetBlocks();
    void BuildSprites();
    void PlaceBlock(int index, int offset);
    void ReturnBlock(int index);
    void LayoutStack();
    void PlayPlace();
    void ShowRest(bool rest);
    int BlockAt(lv_obj_t* target) const;
    static void Event(lv_event_t* event);
};
#endif

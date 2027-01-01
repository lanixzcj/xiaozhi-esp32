#pragma once
#include "sdkconfig.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <lvgl.h>
#include <atomic>
#include "display.h"
#include "live_face_logic.h"

using LiveFaceToy = LiveFaceLogic::ToyId;

class AnimalTouchGame;
class TransportTouchGame;
class DotTapGame;
class PhotoPuzzleGame;
class ClockTool;
class BubbleGame;
class PaintGame;
class MusicBoxGame;
class XylophoneGame;
class TiltBallGame;
class BlockStackGame;

// One home button opens a paged 2x2 toy shelf. Games stay separate overlays.
class ToyShelf {
public:
    static constexpr int kItems = 11;
    static constexpr int kPerPage = 4;
    static constexpr int kPages = 3;

    ToyShelf(Display* display, AnimalTouchGame* animal, TransportTouchGame* transport,
             DotTapGame* dots, PhotoPuzzleGame* puzzle, ClockTool* clock, BubbleGame* bubbles,
             PaintGame* paint, MusicBoxGame* music, XylophoneGame* xylophone, TiltBallGame* ball,
             BlockStackGame* blocks);
    void Initialize();
    void RequestExit();
    void RequestLaunch(LiveFaceToy toy);
    bool IsVisible() const { return visible_.load(); }
    bool AnyPlayVisible() const;
    int page() const { return page_; }

private:
    Display* display_;
    AnimalTouchGame* animal_;
    TransportTouchGame* transport_;
    DotTapGame* dots_;
    PhotoPuzzleGame* puzzle_;
    ClockTool* clock_;
    BubbleGame* bubbles_;
    PaintGame* paint_;
    MusicBoxGame* music_;
    XylophoneGame* xylophone_;
    TiltBallGame* ball_;
    BlockStackGame* blocks_;
    lv_obj_t* entry_ = nullptr;
    lv_obj_t* panel_ = nullptr;
    lv_obj_t* tiles_[kPerPage] = {};
    lv_obj_t* icons_[kPerPage] = {};
    lv_obj_t* labels_[kPerPage] = {};
    lv_obj_t* dots_ui_[kPages] = {};
    lv_obj_t* prev_ = nullptr;
    lv_obj_t* next_ = nullptr;
    lv_obj_t* back_ = nullptr;
    std::atomic<bool> visible_{false};
    std::atomic<bool> poll_pending_{false};
    int page_ = 0;
    bool waiting_ = false;
    bool swiped_ = false;
    lv_point_t press_{};

    void OpenShelf();
    void CloseShelf();
    void ShowPage();
    void Launch(int slot);
    void LaunchItem(int item);
    void Poll();
    void DrawIcon(int slot, int item);
    static void Event(lv_event_t* event);
};
#endif

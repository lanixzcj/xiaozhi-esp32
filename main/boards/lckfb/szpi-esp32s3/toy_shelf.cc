#include "toy_shelf.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include "animal_touch_game.h"
#include "application.h"
#include "block_stack_game.h"
#include "bubble_game.h"
#include "clock_tool.h"
#include "dot_tap_game.h"
#include "music_box_game.h"
#include "paint_game.h"
#include "photo_puzzle_game.h"
#include "tilt_ball_game.h"
#include "transport_touch_game.h"
#include "xylophone_game.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr const char* kName[ToyShelf::kItems] = {"动物", "交通",   "点点点", "拼图", "时钟", "泡泡",
                                                 "涂鸦", "音乐盒", "小木琴", "滚球", "积木"};
constexpr uint32_t kColor[ToyShelf::kItems] = {0xF6D7A8, 0xF0C48A, 0xF5C400, 0xC9B6F2,
                                               0xE2DFC4, 0xA9D8F5, 0xF7B6D2, 0xF7D36B,
                                               0xB7E3C0, 0x8FCBE8, 0xF0C48A};

lv_obj_t* Box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color) {
    auto obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}
lv_obj_t* Label(lv_obj_t* parent, const char* text) {
    auto obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_color(obj, lv_color_hex(kInk), 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
lv_obj_t* Button(lv_obj_t* parent, const char* text, int x, int y, int w, int h) {
    auto obj = Box(parent, x, y, w, h, 0xE2DFC4);
    lv_obj_set_style_radius(obj, 12, 0);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    auto label = Label(obj, text);
    lv_obj_center(label);
    return obj;
}
lv_obj_t* Dot(lv_obj_t* parent, int x, int y, int size, uint32_t color) {
    auto obj = Box(parent, x, y, size, size, color);
    lv_obj_set_style_radius(obj, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}
}  // namespace

ToyShelf::ToyShelf(Display* display, AnimalTouchGame* animal, TransportTouchGame* transport,
                   DotTapGame* dots, PhotoPuzzleGame* puzzle, ClockTool* clock, BubbleGame* bubbles,
                   PaintGame* paint, MusicBoxGame* music, XylophoneGame* xylophone,
                   TiltBallGame* ball, BlockStackGame* blocks)
    : display_(display),
      animal_(animal),
      transport_(transport),
      dots_(dots),
      puzzle_(puzzle),
      clock_(clock),
      bubbles_(bubbles),
      paint_(paint),
      music_(music),
      xylophone_(xylophone),
      ball_(ball),
      blocks_(blocks) {}

void ToyShelf::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    ToyShelfOwnsHome() = true;
    HideRegisteredHomeEntries();
    entry_ = Button(lv_layer_top(), "玩具", kHomeToyX, 30, kHomeToyW, kHomeToyH);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    lv_obj_set_style_radius(entry_, 14, 0);
    PositionToyEntry(entry_, display_);
    auto lid = Box(entry_, 10, 8, 22, 10, 0xC9B48A);
    lv_obj_set_style_radius(lid, 4, 0);
    lv_obj_remove_flag(lid, LV_OBJ_FLAG_CLICKABLE);
    auto box = Box(entry_, 8, 16, 26, 20, 0xE8C98A);
    lv_obj_set_style_radius(box, 4, 0);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(lv_obj_get_child(entry_, 0), LV_ALIGN_RIGHT_MID, -8, 0);

    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_CLICKABLE);
    auto title = Label(panel_, "玩具");
    lv_obj_set_pos(title, 128, 12);
    back_ = Button(panel_, "返回", 8, 6, 72, 38);
    for (int i = 0; i < kPerPage; ++i) {
        const int x = 12 + (i % 2) * 152;
        const int y = 50 + (i / 2) * 78;
        tiles_[i] = Box(panel_, x, y, 144, 72, 0xF6E7C1);
        lv_obj_set_style_radius(tiles_[i], 16, 0);
        lv_obj_add_flag(tiles_[i], LV_OBJ_FLAG_CLICKABLE);
        icons_[i] = Box(tiles_[i], 10, 12, 48, 48, 0xFFFFFF);
        lv_obj_set_style_radius(icons_[i], 12, 0);
        lv_obj_remove_flag(icons_[i], LV_OBJ_FLAG_CLICKABLE);
        labels_[i] = Label(tiles_[i], "");
        lv_obj_set_pos(labels_[i], 64, 24);
    }
    prev_ = Button(panel_, LV_SYMBOL_LEFT, 12, 200, 64, 36);
    next_ = Button(panel_, LV_SYMBOL_RIGHT, 244, 200, 64, 36);
    lv_obj_set_style_text_font(prev_, LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_font(next_, LV_FONT_DEFAULT, 0);
    for (int i = 0; i < kPages; ++i)
        dots_ui_[i] = Dot(panel_, 140 + i * 16, 212, 12, 0xC9B48A);
    lv_obj_add_event_cb(entry_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(panel_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(back_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(prev_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(next_, Event, LV_EVENT_ALL, this);
    for (auto* tile : tiles_)
        lv_obj_add_event_cb(tile, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    ShowPage();
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<ToyShelf*>(lv_timer_get_user_data(timer));
            if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        80, this);
}

void ToyShelf::DrawIcon(int slot, int item) {
    auto* icon = icons_[slot];
    lv_obj_clean(icon);
    lv_obj_set_style_bg_color(icon, lv_color_hex(kColor[item]), 0);
    if (item == 0) {
        Dot(icon, 10, 12, 28, 0xFFF8EA);
        Dot(icon, 16, 18, 6, kInk);
        Dot(icon, 26, 18, 6, kInk);
    } else if (item == 1) {
        auto body = Box(icon, 8, 18, 32, 14, 0xE23B3B);
        lv_obj_set_style_radius(body, 4, 0);
        Dot(icon, 12, 28, 8, kInk);
        Dot(icon, 28, 28, 8, kInk);
    } else if (item == 2) {
        Dot(icon, 8, 18, 12, 0xF5C400);
        Dot(icon, 20, 10, 12, 0xE23B3B);
        Dot(icon, 28, 24, 12, 0x2E7BD6);
    } else if (item == 3) {
        Box(icon, 8, 12, 14, 24, 0x8FCBE8);
        Box(icon, 26, 12, 14, 24, 0xF7D36B);
    } else if (item == 4) {
        Dot(icon, 8, 8, 32, 0xFFF8EA);
        Box(icon, 22, 14, 3, 12, kInk);
        Box(icon, 22, 22, 10, 3, kInk);
    } else if (item == 5) {
        Dot(icon, 8, 10, 18, 0xF7B6D2);
        Dot(icon, 22, 18, 16, 0xA9D8F5);
    } else if (item == 6) {
        Box(icon, 10, 28, 28, 6, 0xE23B3B);
        Box(icon, 14, 18, 22, 6, 0x2E7BD6);
        Box(icon, 18, 8, 16, 6, 0xF5C400);
    } else if (item == 7) {
        Dot(icon, 10, 22, 12, kInk);
        Box(icon, 20, 10, 4, 18, kInk);
        Dot(icon, 26, 16, 10, kInk);
    } else if (item == 8) {
        Box(icon, 8, 10, 6, 28, 0xE23B3B);
        Box(icon, 16, 14, 6, 24, 0xF5C400);
        Box(icon, 24, 18, 6, 20, 0x2E7BD6);
        Box(icon, 32, 22, 6, 16, 0x3FAE5A);
    } else if (item == 9) {
        Dot(icon, 10, 10, 28, 0x2E7BD6);
    } else {
        Box(icon, 8, 28, 32, 10, 0xF08A6A);
        Box(icon, 14, 16, 20, 10, 0x6CB4E8);
        Box(icon, 18, 6, 12, 10, 0xF0C84A);
    }
}

void ToyShelf::ShowPage() {
    for (int slot = 0; slot < kPerPage; ++slot) {
        const int item = page_ * kPerPage + slot;
        if (item >= kItems) {
            lv_obj_add_flag(tiles_[slot], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(tiles_[slot], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(tiles_[slot], lv_color_hex(0xFFF6E4), 0);
        lv_label_set_text(labels_[slot], kName[item]);
        DrawIcon(slot, item);
    }
    for (int i = 0; i < kPages; ++i)
        lv_obj_set_style_bg_color(dots_ui_[i], lv_color_hex(i == page_ ? 0x41382F : 0xC9B48A), 0);
}

bool ToyShelf::AnyPlayVisible() const {
    return (animal_ && animal_->IsVisible()) || (transport_ && transport_->IsVisible()) ||
           (dots_ && dots_->IsVisible()) || (puzzle_ && puzzle_->IsVisible()) ||
           (clock_ && clock_->IsVisible()) || (bubbles_ && bubbles_->IsVisible()) ||
           (paint_ && paint_->IsVisible()) || (music_ && music_->IsVisible()) ||
           (xylophone_ && xylophone_->IsVisible()) || (ball_ && ball_->IsVisible()) ||
           (blocks_ && blocks_->IsVisible());
}

void ToyShelf::OpenShelf() {
    if (AnyPlayVisible())
        return;
    DisplayLockGuard lock(display_);
    if (!lock)
        return;
    visible_.store(true);
    waiting_ = false;
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowPage();
}

void ToyShelf::CloseShelf() {
    DisplayLockGuard lock(display_);
    if (!lock)
        return;
    visible_.store(false);
    waiting_ = false;
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    PositionToyEntry(entry_, display_);
    lv_obj_remove_flag(entry_, LV_OBJ_FLAG_HIDDEN);
}

void ToyShelf::RequestExit() {
    Application::GetInstance().Schedule([this]() { CloseShelf(); });
}

void ToyShelf::RequestLaunch(LiveFaceToy toy) {
    Application::GetInstance().Schedule([this, toy]() {
        if (visible_.load() || AnyPlayVisible())
            return;
        int slot = -1;
        switch (toy) {
            case LiveFaceToy::Animal:
                slot = 0;
                break;
            case LiveFaceToy::Transport:
                slot = 1;
                break;
            case LiveFaceToy::Dots:
                slot = 2;
                break;
            case LiveFaceToy::Puzzle:
                slot = 3;
                break;
            case LiveFaceToy::Clock:
                slot = 4;
                break;
            case LiveFaceToy::Bubbles:
                slot = 5;
                break;
            case LiveFaceToy::Paint:
                slot = 6;
                break;
            case LiveFaceToy::Music:
                slot = 7;
                break;
            case LiveFaceToy::Xylo:
                slot = 8;
                break;
            case LiveFaceToy::Ball:
                slot = 9;
                break;
            case LiveFaceToy::Blocks:
                slot = 10;
                break;
            case LiveFaceToy::None:
                break;
        }
        if (slot >= 0)
            LaunchItem(slot);
    });
}

void ToyShelf::LaunchItem(int item) {
    if (item < 0 || item >= kItems || AnyPlayVisible())
        return;
    DisplayLockGuard lock(display_);
    if (lock) {
        visible_.store(false);
        waiting_ = true;
        lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    }
    switch (item) {
        case 0:
            if (animal_)
                animal_->RequestEnter();
            break;
        case 1:
            if (transport_)
                transport_->RequestEnter();
            break;
        case 2:
            if (dots_)
                dots_->RequestEnter();
            break;
        case 3:
            if (puzzle_)
                puzzle_->RequestEnter();
            break;
        case 4:
            if (clock_)
                clock_->RequestEnter();
            break;
        case 5:
            if (bubbles_)
                bubbles_->RequestEnter();
            break;
        case 6:
            if (paint_)
                paint_->RequestEnter();
            break;
        case 7:
            if (music_)
                music_->RequestEnter();
            break;
        case 8:
            if (xylophone_)
                xylophone_->RequestEnter();
            break;
        case 9:
            if (ball_)
                ball_->RequestEnter();
            break;
        case 10:
            if (blocks_)
                blocks_->RequestEnter();
            break;
    }
}

void ToyShelf::Launch(int slot) { LaunchItem(page_ * kPerPage + slot); }

void ToyShelf::Poll() {
    HideRegisteredHomeEntries();
    if (waiting_ && !AnyPlayVisible()) {
        waiting_ = false;
        OpenShelf();
        return;
    }
    if (!visible_.load() && !waiting_ && entry_ && !AnyPlayVisible()) {
        PositionToyEntry(entry_, display_);
        lv_obj_remove_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    }
}

void ToyShelf::Event(lv_event_t* event) {
    auto* self = static_cast<ToyShelf*>(lv_event_get_user_data(event));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(event));
    const auto code = lv_event_get_code(event);
    if (target == self->entry_ && code == LV_EVENT_SHORT_CLICKED) {
        Application::GetInstance().Schedule([self]() { self->OpenShelf(); });
        return;
    }
    if (target == self->back_ && (code == LV_EVENT_CLICKED || code == LV_EVENT_SHORT_CLICKED)) {
        self->RequestExit();
        return;
    }
    if (!self->visible_.load())
        return;
    if (target == self->prev_ && code == LV_EVENT_SHORT_CLICKED) {
        self->page_ = (self->page_ + kPages - 1) % kPages;
        self->ShowPage();
        return;
    }
    if (target == self->next_ && code == LV_EVENT_SHORT_CLICKED) {
        self->page_ = (self->page_ + 1) % kPages;
        self->ShowPage();
        return;
    }
    if (code == LV_EVENT_PRESSED) {
        auto input = lv_event_get_indev(event);
        if (input)
            lv_indev_get_point(input, &self->press_);
        self->swiped_ = false;
        return;
    }
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        auto input = lv_event_get_indev(event);
        lv_point_t point = self->press_;
        if (input)
            lv_indev_get_point(input, &point);
        const int dx = point.x - self->press_.x;
        if (dx <= -40) {
            self->page_ = (self->page_ + 1) % kPages;
            self->swiped_ = true;
            self->ShowPage();
        } else if (dx >= 40) {
            self->page_ = (self->page_ + kPages - 1) % kPages;
            self->swiped_ = true;
            self->ShowPage();
        }
        return;
    }
    if (code != LV_EVENT_SHORT_CLICKED)
        return;
    if (self->swiped_) {
        self->swiped_ = false;
        return;
    }
    for (int slot = 0; slot < kPerPage; ++slot) {
        if (target == self->tiles_[slot]) {
            Application::GetInstance().Schedule([self, slot]() { self->Launch(slot); });
            return;
        }
    }
}
#endif

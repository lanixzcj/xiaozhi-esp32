#include "bubble_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cmath>
#include "application.h"
#include "gentle_play_sounds.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xEAF6FF;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kColors[BubbleGame::kBubbles] = {0xF7B6D2, 0xF8E08A, 0xA9D8F5, 0xC9B6F2,
                                                    0xB7E3C0};
constexpr float kSizes[BubbleGame::kBubbles] = {64, 56, 68, 52, 60};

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
}  // namespace

BubbleGame::BubbleGame(Display* display, AccelSource* accel) : display_(display), accel_(accel) {}

uint32_t BubbleGame::NextRand() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return rng_;
}

void BubbleGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    entry_ = Button(lv_layer_top(), "泡泡", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < kBubbles; ++i) {
        auto bubble = lv_obj_create(panel_);
        lv_obj_remove_style_all(bubble);
        lv_obj_set_style_radius(bubble, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(bubble, 3, 0);
        lv_obj_set_style_border_color(bubble, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_opa(bubble, LV_OPA_COVER, 0);
        lv_obj_add_flag(bubble, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);
        auto shine = lv_obj_create(bubble);
        lv_obj_remove_style_all(shine);
        lv_obj_set_size(shine, 10, 10);
        lv_obj_set_pos(shine, 12, 10);
        lv_obj_set_style_radius(shine, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(shine, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(shine, LV_OPA_COVER, 0);
        lv_obj_remove_flag(shine, LV_OBJ_FLAG_CLICKABLE);
        bubbles_[i] = bubble;
    }
    ripple_ = lv_obj_create(panel_);
    lv_obj_remove_style_all(ripple_);
    lv_obj_set_style_radius(ripple_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ripple_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ripple_, 3, 0);
    lv_obj_set_style_border_color(ripple_, lv_color_hex(0x7EB6D9), 0);
    lv_obj_set_style_border_opa(ripple_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(ripple_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
    rest_ = Box(panel_, 0, 0, 320, 240, 0xFFF8EA);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_CLICKABLE);
    auto message = Label(rest_, "休息一下吧");
    lv_obj_set_width(message, 320);
    lv_obj_align(message, LV_ALIGN_TOP_MID, 0, 36);
    auto detail = Label(rest_, "和爸爸妈妈再玩");
    lv_obj_set_width(detail, 300);
    lv_obj_set_style_text_align(detail, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(detail, LV_ALIGN_TOP_MID, 0, 72);
    restart_ = Button(rest_, "家长长按再玩", 40, 120, 240, 52);
    back_ = Button(panel_, "返回", 236, 4, 72, 38);
    lv_obj_add_event_cb(entry_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(panel_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(back_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(restart_, Event, LV_EVENT_ALL, this);
    for (auto* bubble : bubbles_)
        lv_obj_add_event_cb(bubble, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<BubbleGame*>(lv_timer_get_user_data(timer));
            if (!self->visible_.load()) {
                self->UpdateEntryPosition();
            } else if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        55, this);
}

void BubbleGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 0, 0); }

void BubbleGame::Spawn(int index, uint32_t now) {
    auto& bubble = body_[index];
    bubble.size = kSizes[index];
    bubble.color = kColors[index];
    bubble.x = float(8 + NextRand() % uint32_t(320 - int(bubble.size) - 16));
    bubble.y = float(48 + NextRand() % uint32_t(240 - int(bubble.size) - 56));
    bubble.vx = ((NextRand() % 9) - 4) * 4.0f;
    bubble.vy = ((NextRand() % 7) - 3) * 3.5f;
    bubble.alive = true;
    bubble.respawn_at = now;
    bubble.drawn_x = -1;
    bubble.drawn_y = -1;
    lv_obj_set_size(bubbles_[index], int(bubble.size), int(bubble.size));
    lv_obj_set_style_bg_color(bubbles_[index], lv_color_hex(bubble.color), 0);
    ShowBubble(index);
}

void BubbleGame::ShowBubble(int index) {
    auto& bubble = body_[index];
    auto* obj = bubbles_[index];
    if (!bubble.alive) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        bubble.drawn_x = -1;
        bubble.drawn_y = -1;
        return;
    }
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    const int x = int(bubble.x);
    const int y = int(bubble.y);
    if (x == bubble.drawn_x && y == bubble.drawn_y)
        return;
    bubble.drawn_x = x;
    bubble.drawn_y = y;
    lv_obj_set_pos(obj, x, y);
}

void BubbleGame::Ripple(int x, int y, int size, uint32_t now) {
    lv_obj_remove_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(ripple_, size, size);
    lv_obj_set_pos(ripple_, x - size / 2, y - size / 2);
    lv_obj_move_foreground(back_);
    ripple_until_ = now + 280;
}

void BubbleGame::Pop(int index, uint32_t now) {
    auto& bubble = body_[index];
    if (!bubble.alive)
        return;
    Ripple(int(bubble.x + bubble.size / 2), int(bubble.y + bubble.size / 2), int(bubble.size), now);
    bubble.alive = false;
    bubble.respawn_at = now + 420;
    ShowBubble(index);
    auto& app = Application::GetInstance();
    if (app.GetAudioService().IsPlaybackIdle())
        app.PlayLocalInteractionSound(gentle_play_sounds::Get(gentle_play_sounds::Cue::Pop));
}

void BubbleGame::ShowRest(bool rest) {
    if (rest) {
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
        Application::GetInstance().GetAudioService().ResetDecoder();
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void BubbleGame::Enter() {
    auto& app = Application::GetInstance();
    if (visible_.load() || app.IsLocalInteractionActive() || !app.BeginLocalInteraction()) {
        if (!visible_.load())
            display_->ShowNotification("请稍等", 2000);
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock) {
        app.EndLocalInteraction();
        return;
    }
    ++generation_;
    session_.Start(lv_tick_get());
    tilt_.Reset();
    rng_ = lv_tick_get() | 1u;
    last_ms_ = lv_tick_get();
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    for (int i = 0; i < kBubbles; ++i)
        Spawn(i, last_ms_);
    lv_obj_move_foreground(back_);
}

void BubbleGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void BubbleGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void BubbleGame::Exit() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    ++generation_;
    session_.Close();
    visible_.store(false);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    UpdateEntryPosition();
    RevealHomeEntry(entry_);
    Application::GetInstance().EndLocalInteraction();
}

void BubbleGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    ShowRest(false);
    last_ms_ = lv_tick_get();
    for (int i = 0; i < kBubbles; ++i)
        Spawn(i, last_ms_);
    lv_obj_move_foreground(back_);
}

void BubbleGame::Poll() {
    auto& app = Application::GetInstance();
    if (!app.IsLocalInteractionActive()) {
        Exit();
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    const uint32_t now = lv_tick_get();
    if (session_.Tick(now))
        ShowRest(true);
    if (session_.resting())
        return;
    int pull_x = 0;
    int pull_y = 0;
    tilt_.Read(accel_, pull_x, pull_y);
    float dt = uint32_t(now - last_ms_) / 1000.f;
    last_ms_ = now;
    if (dt <= 0.f)
        return;
    if (dt > 0.08f)
        dt = 0.08f;
    if (ripple_until_ && now >= ripple_until_) {
        lv_obj_add_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
        ripple_until_ = 0;
    }
    for (int i = 0; i < kBubbles; ++i) {
        auto& bubble = body_[i];
        if (!bubble.alive) {
            if (now >= bubble.respawn_at)
                Spawn(i, now);
            continue;
        }
        bubble.vx += (pull_x / 1000.f) * 90.f * dt;
        bubble.vy += (pull_y / 1000.f) * 90.f * dt;
        bubble.vx += std::sin((now + i * 400) / 700.f) * 2.f * dt;
        bubble.vy += std::cos((now + i * 250) / 900.f) * 1.5f * dt;
        bubble.vx *= 0.996f;
        bubble.vy *= 0.996f;
        if (bubble.vx > 28.f)
            bubble.vx = 28.f;
        else if (bubble.vx < -28.f)
            bubble.vx = -28.f;
        if (bubble.vy > 24.f)
            bubble.vy = 24.f;
        else if (bubble.vy < -24.f)
            bubble.vy = -24.f;
        bubble.x += bubble.vx * dt;
        bubble.y += bubble.vy * dt;
        const float max_x = 320.f - bubble.size - 4.f;
        const float max_y = 236.f - bubble.size;
        if (bubble.x < 4.f) {
            bubble.x = 4.f;
            bubble.vx = std::fabs(bubble.vx);
        } else if (bubble.x > max_x) {
            bubble.x = max_x;
            bubble.vx = -std::fabs(bubble.vx);
        }
        if (bubble.y < 44.f) {
            bubble.y = 44.f;
            bubble.vy = std::fabs(bubble.vy);
        } else if (bubble.y > max_y) {
            bubble.y = max_y;
            bubble.vy = -std::fabs(bubble.vy);
        }
        ShowBubble(i);
    }
}

void BubbleGame::Event(lv_event_t* event) {
    auto* self = static_cast<BubbleGame*>(lv_event_get_user_data(event));
    auto* target = static_cast<lv_obj_t*>(lv_event_get_target(event));
    const auto code = lv_event_get_code(event);
    if (target == self->back_ && (code == LV_EVENT_CLICKED || code == LV_EVENT_SHORT_CLICKED)) {
        self->RequestExit();
        return;
    }
    if (target == self->entry_ && code == LV_EVENT_SHORT_CLICKED) {
        Application::GetInstance().Schedule([self]() { self->Enter(); });
        return;
    }
    if (target == self->restart_) {
        if (code == LV_EVENT_PRESSED) {
            self->pressed_ = true;
            self->pressed_at_ = lv_tick_get();
        } else if (code == LV_EVENT_PRESS_LOST) {
            self->pressed_ = false;
        } else if (code == LV_EVENT_RELEASED) {
            const bool restart = self->pressed_ && uint32_t(lv_tick_get() - self->pressed_at_) >=
                                                       GentleSession::kParentHoldMs;
            self->pressed_ = false;
            if (restart)
                Application::GetInstance().Schedule([self]() { self->Restart(); });
        }
        return;
    }
    if (!self->visible_.load() || self->session_.resting() || code != LV_EVENT_SHORT_CLICKED)
        return;
    const uint32_t now = lv_tick_get();
    for (int i = 0; i < kBubbles; ++i) {
        if (target == self->bubbles_[i]) {
            self->Pop(i, now);
            return;
        }
    }
    if (target == self->panel_) {
        auto input = lv_event_get_indev(event);
        lv_point_t point{160, 120};
        if (input)
            lv_indev_get_point(input, &point);
        self->Ripple(point.x, point.y, 22, now);
        auto& app = Application::GetInstance();
        if (app.GetAudioService().IsPlaybackIdle())
            app.PlayLocalInteractionSound(gentle_play_sounds::Get(gentle_play_sounds::Cue::Ripple));
    }
}
#endif

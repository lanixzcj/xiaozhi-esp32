#include "tilt_ball_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cmath>
#include "application.h"
#include "gentle_play_sounds.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr int kBall = 56;
constexpr int kStar = 36;
constexpr uint32_t kStarColor[TiltBallGame::kStars] = {0xF5C400, 0xF08A24, 0xE23B3B};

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
void SetScale(void* object, int32_t value) {
    lv_obj_set_style_transform_scale(static_cast<lv_obj_t*>(object), value, 0);
}
}  // namespace

TiltBallGame::TiltBallGame(Display* display, AccelSource* accel)
    : display_(display), accel_(accel) {}

uint32_t TiltBallGame::NextRand() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return rng_;
}

void TiltBallGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    entry_ = Button(lv_layer_top(), "滚球", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_CLICKABLE);
    ball_ = Box(panel_, 132, 100, kBall, kBall, 0x2E7BD6);
    lv_obj_set_style_radius(ball_, LV_RADIUS_CIRCLE, 0);
    lv_obj_remove_flag(ball_, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < kStars; ++i) {
        stars_[i] = Box(panel_, 20, 60, kStar, kStar, kStarColor[i]);
        lv_obj_set_style_radius(stars_[i], 8, 0);
        lv_obj_set_style_transform_pivot_x(stars_[i], kStar / 2, 0);
        lv_obj_set_style_transform_pivot_y(stars_[i], kStar / 2, 0);
        lv_obj_remove_flag(stars_[i], LV_OBJ_FLAG_CLICKABLE);
    }
    rest_ = Box(panel_, 0, 0, 320, 240, kPaper);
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
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<TiltBallGame*>(lv_timer_get_user_data(timer));
            if (!self->visible_.load()) {
                self->UpdateEntryPosition();
            } else if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        33, this);
}

void TiltBallGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 4, 0); }

void TiltBallGame::MoveStar(int index) {
    star_x_[index] = 12 + int(NextRand() % 250);
    star_y_[index] = 52 + int(NextRand() % 140);
    lv_obj_set_pos(stars_[index], star_x_[index], star_y_[index]);
}

void TiltBallGame::PlaceStars() {
    for (int i = 0; i < kStars; ++i) {
        MoveStar(i);
        sparkle_until_[i] = 0;
        lv_obj_set_style_transform_scale(stars_[i], LV_SCALE_NONE, 0);
    }
}

void TiltBallGame::Nudge(int tx, int ty) {
    const float cx = x_ + kBall / 2.f;
    const float cy = y_ + kBall / 2.f;
    vx_ += (tx - cx) * 1.8f;
    vy_ += (ty - cy) * 1.8f;
}

void TiltBallGame::ShowRest(bool rest) {
    if (rest) {
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
        Application::GetInstance().GetAudioService().ResetDecoder();
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void TiltBallGame::Enter() {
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
    x_ = 132;
    y_ = 100;
    vx_ = vy_ = 0;
    last_ms_ = lv_tick_get();
    imu_live_ = false;
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    PlaceStars();
    lv_obj_set_pos(ball_, int(x_), int(y_));
    lv_obj_move_foreground(ball_);
    lv_obj_move_foreground(back_);
}

void TiltBallGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void TiltBallGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void TiltBallGame::Exit() {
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

void TiltBallGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    x_ = 132;
    y_ = 100;
    vx_ = vy_ = 0;
    last_ms_ = lv_tick_get();
    ShowRest(false);
    PlaceStars();
    lv_obj_set_pos(ball_, int(x_), int(y_));
    lv_obj_move_foreground(back_);
}

void TiltBallGame::Poll() {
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
    imu_live_ = tilt_.Read(accel_, pull_x, pull_y) && tilt_.ready();
    float dt = uint32_t(now - last_ms_) / 1000.f;
    last_ms_ = now;
    if (dt <= 0.f)
        return;
    if (dt > 0.08f)
        dt = 0.08f;
    vx_ += (pull_x / 1000.f) * 520.f * dt;
    vy_ += (pull_y / 1000.f) * 520.f * dt;
    vx_ *= 0.985f;
    vy_ *= 0.985f;
    x_ += vx_ * dt;
    y_ += vy_ * dt;
    if (x_ < 4.f) {
        x_ = 4.f;
        vx_ = std::fabs(vx_) * 0.4f;
    } else if (x_ > 320.f - kBall - 4.f) {
        x_ = 320.f - kBall - 4.f;
        vx_ = -std::fabs(vx_) * 0.4f;
    }
    if (y_ < 46.f) {
        y_ = 46.f;
        vy_ = std::fabs(vy_) * 0.4f;
    } else if (y_ > 240.f - kBall - 4.f) {
        y_ = 240.f - kBall - 4.f;
        vy_ = -std::fabs(vy_) * 0.4f;
    }
    lv_obj_set_pos(ball_, int(x_ + 0.5f), int(y_ + 0.5f));
    const float cx = x_ + kBall / 2.f;
    const float cy = y_ + kBall / 2.f;
    for (int i = 0; i < kStars; ++i) {
        if (sparkle_until_[i] && now >= sparkle_until_[i]) {
            sparkle_until_[i] = 0;
            MoveStar(i);
            lv_obj_set_style_transform_scale(stars_[i], LV_SCALE_NONE, 0);
        }
        if (sparkle_until_[i])
            continue;
        const float sx = star_x_[i] + kStar / 2.f;
        const float sy = star_y_[i] + kStar / 2.f;
        const float dx = cx - sx;
        const float dy = cy - sy;
        if (dx * dx + dy * dy < 42.f * 42.f) {
            sparkle_until_[i] = now + 420;
            lv_anim_t anim;
            lv_anim_init(&anim);
            lv_anim_set_var(&anim, stars_[i]);
            lv_anim_set_exec_cb(&anim, SetScale);
            lv_anim_set_values(&anim, LV_SCALE_NONE, LV_SCALE_NONE + 50);
            lv_anim_set_duration(&anim, 160);
            lv_anim_set_reverse_duration(&anim, 180);
            lv_anim_start(&anim);
            if (app.GetAudioService().IsPlaybackIdle())
                app.PlayLocalInteractionSound(
                    gentle_play_sounds::Get(gentle_play_sounds::Cue::StarHit));
        }
    }
    lv_obj_move_foreground(ball_);
    lv_obj_move_foreground(back_);
}

void TiltBallGame::Event(lv_event_t* event) {
    auto* self = static_cast<TiltBallGame*>(lv_event_get_user_data(event));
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
        } else if (code == LV_EVENT_RELEASED) {
            const bool restart = self->pressed_ && uint32_t(lv_tick_get() - self->pressed_at_) >=
                                                       GentleSession::kParentHoldMs;
            self->pressed_ = false;
            if (restart)
                Application::GetInstance().Schedule([self]() { self->Restart(); });
        } else if (code == LV_EVENT_PRESS_LOST) {
            self->pressed_ = false;
        }
        return;
    }
    if (!self->visible_.load() || self->session_.resting() || code != LV_EVENT_SHORT_CLICKED)
        return;
    if (target == self->panel_ && !self->imu_live_) {
        auto input = lv_event_get_indev(event);
        lv_point_t point{160, 120};
        if (input)
            lv_indev_get_point(input, &point);
        self->Nudge(point.x, point.y);
    }
}
#endif

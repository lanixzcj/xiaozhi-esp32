#include "music_box_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include "application.h"
#include "gentle_play_sounds.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kCard[MusicBoxGame::kSongs] = {0xF7D36B, 0xF0A36B, 0x8FCBE8, 0xC9B6F2};
constexpr const char* kTitle[MusicBoxGame::kSongs] = {"星星", "老虎", "小船", "小羊"};
constexpr gentle_play_sounds::Cue kCue[MusicBoxGame::kSongs] = {
    gentle_play_sounds::Cue::Star, gentle_play_sounds::Cue::Tiger, gentle_play_sounds::Cue::Boat,
    gentle_play_sounds::Cue::Lamb};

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

MusicBoxGame::MusicBoxGame(Display* display) : display_(display) {}

void MusicBoxGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    entry_ = Button(lv_layer_top(), "音乐盒", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    for (int i = 0; i < kSongs; ++i) {
        const int x = 12 + (i % 2) * 154;
        const int y = 52 + (i / 2) * 88;
        cards_[i] = Box(panel_, x, y, 142, 80, kCard[i]);
        lv_obj_set_style_radius(cards_[i], 16, 0);
        lv_obj_add_flag(cards_[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_transform_pivot_x(cards_[i], 71, 0);
        lv_obj_set_style_transform_pivot_y(cards_[i], 40, 0);
        auto label = Label(cards_[i], kTitle[i]);
        lv_obj_center(label);
    }
    beat_ = Box(panel_, 148, 18, 24, 24, 0xE2DFC4);
    lv_obj_set_style_radius(beat_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_transform_pivot_x(beat_, 12, 0);
    lv_obj_set_style_transform_pivot_y(beat_, 12, 0);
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
    lv_obj_add_event_cb(back_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(restart_, Event, LV_EVENT_ALL, this);
    for (auto* card : cards_)
        lv_obj_add_event_cb(card, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<MusicBoxGame*>(lv_timer_get_user_data(timer));
            if (!self->visible_.load()) {
                self->UpdateEntryPosition();
            } else if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        80, this);
}

void MusicBoxGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 2, 0); }

void MusicBoxGame::Pulse() {
    if (playing_ < 0)
        return;
    lv_anim_delete(cards_[playing_], SetScale);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, cards_[playing_]);
    lv_anim_set_exec_cb(&anim, SetScale);
    lv_anim_set_values(&anim, LV_SCALE_NONE, LV_SCALE_NONE + 18);
    lv_anim_set_duration(&anim, 140);
    lv_anim_set_reverse_duration(&anim, 160);
    lv_anim_start(&anim);
    lv_anim_delete(beat_, SetScale);
    lv_anim_set_var(&anim, beat_);
    lv_anim_set_values(&anim, LV_SCALE_NONE, LV_SCALE_NONE + 40);
    lv_anim_start(&anim);
}

void MusicBoxGame::Play(int index) {
    if (index < 0 || index >= kSongs)
        return;
    auto& app = Application::GetInstance();
    app.GetAudioService().ResetDecoder();
    playing_ = index;
    beat_ms_ = lv_tick_get();
    for (int i = 0; i < kSongs; ++i) {
        lv_obj_set_style_outline_width(cards_[i], i == index ? 4 : 0, 0);
        lv_obj_set_style_outline_color(cards_[i], lv_color_hex(0x41382F), 0);
        lv_obj_set_style_bg_color(cards_[i], lv_color_hex(kCard[i]), 0);
    }
    app.PlayLocalInteractionSound(gentle_play_sounds::Get(kCue[index]));
    Pulse();
}

void MusicBoxGame::ShowRest(bool rest) {
    if (rest) {
        playing_ = -1;
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
        Application::GetInstance().GetAudioService().ResetDecoder();
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void MusicBoxGame::Enter() {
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
    playing_ = -1;
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void MusicBoxGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void MusicBoxGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void MusicBoxGame::Exit() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    ++generation_;
    session_.Close();
    playing_ = -1;
    visible_.store(false);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    UpdateEntryPosition();
    RevealHomeEntry(entry_);
    Application::GetInstance().EndLocalInteraction();
}

void MusicBoxGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    playing_ = -1;
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void MusicBoxGame::Poll() {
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
    if (playing_ >= 0 && app.GetAudioService().IsPlaybackIdle()) {
        playing_ = -1;
        return;
    }
    if (playing_ >= 0 && uint32_t(now - beat_ms_) >= 280) {
        beat_ms_ = now;
        Pulse();
    }
}

void MusicBoxGame::Event(lv_event_t* event) {
    auto* self = static_cast<MusicBoxGame*>(lv_event_get_user_data(event));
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
    for (int i = 0; i < kSongs; ++i) {
        if (target == self->cards_[i]) {
            Application::GetInstance().Schedule([self, i]() {
                DisplayLockGuard lock(self->display_);
                if (lock && self->visible_.load() && !self->session_.resting())
                    self->Play(i);
            });
            return;
        }
    }
}
#endif

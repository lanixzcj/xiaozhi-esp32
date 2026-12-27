#include "xylophone_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include "application.h"
#include "gentle_play_sounds.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kBar[XylophoneGame::kBars] = {0xE23B3B, 0xF08A24, 0xF5C400,
                                                 0x3FAE5A, 0x2E7BD6, 0x8B5FBF};
constexpr int kHeight[XylophoneGame::kBars] = {150, 140, 130, 120, 110, 100};
constexpr gentle_play_sounds::Cue kCue[XylophoneGame::kBars] = {
    gentle_play_sounds::Cue::C5, gentle_play_sounds::Cue::D5, gentle_play_sounds::Cue::E5,
    gentle_play_sounds::Cue::G5, gentle_play_sounds::Cue::A5, gentle_play_sounds::Cue::C6};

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
void SetY(void* object, int32_t value) { lv_obj_set_y(static_cast<lv_obj_t*>(object), value); }
}  // namespace

XylophoneGame::XylophoneGame(Display* display) : display_(display) {}

void XylophoneGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    entry_ = Button(lv_layer_top(), "小木琴", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    for (int i = 0; i < kBars; ++i) {
        const int x = 10 + i * 52;
        const int y = 220 - kHeight[i];
        bars_[i] = Box(panel_, x, y, 46, kHeight[i], kBar[i]);
        lv_obj_set_style_radius(bars_[i], 10, 0);
        lv_obj_add_flag(bars_[i], LV_OBJ_FLAG_CLICKABLE);
    }
    ripple_ = lv_obj_create(panel_);
    lv_obj_remove_style_all(ripple_);
    lv_obj_set_style_radius(ripple_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ripple_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ripple_, 3, 0);
    lv_obj_set_style_border_color(ripple_, lv_color_hex(0xFFFFFF), 0);
    lv_obj_remove_flag(ripple_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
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
    for (auto* bar : bars_)
        lv_obj_add_event_cb(bar, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<XylophoneGame*>(lv_timer_get_user_data(timer));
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

void XylophoneGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 3, 0); }

void XylophoneGame::Strike(int index) {
    if (index < 0 || index >= kBars)
        return;
    auto* bar = bars_[index];
    const int y = 220 - kHeight[index];
    lv_anim_delete(bar, SetY);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, bar);
    lv_anim_set_exec_cb(&anim, SetY);
    lv_anim_set_values(&anim, y + 8, y);
    lv_anim_set_duration(&anim, 160);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
    lv_anim_start(&anim);
    lv_obj_remove_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(ripple_, 28, 28);
    lv_obj_set_pos(ripple_, lv_obj_get_x(bar) + 9, y + 16);
    lv_obj_move_foreground(ripple_);
    lv_obj_move_foreground(back_);
    ripple_until_ = lv_tick_get() + 220;
    auto& app = Application::GetInstance();
    app.GetAudioService().ResetDecoder();
    app.PlayLocalInteractionSound(gentle_play_sounds::Get(kCue[index]));
}

void XylophoneGame::ShowRest(bool rest) {
    if (rest) {
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
        Application::GetInstance().GetAudioService().ResetDecoder();
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void XylophoneGame::Enter() {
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
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void XylophoneGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void XylophoneGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void XylophoneGame::Exit() {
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

void XylophoneGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void XylophoneGame::Poll() {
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
    if (ripple_until_ && now >= ripple_until_) {
        lv_obj_add_flag(ripple_, LV_OBJ_FLAG_HIDDEN);
        ripple_until_ = 0;
    }
}

void XylophoneGame::Event(lv_event_t* event) {
    auto* self = static_cast<XylophoneGame*>(lv_event_get_user_data(event));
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
    for (int i = 0; i < kBars; ++i) {
        if (target == self->bars_[i]) {
            Application::GetInstance().Schedule([self, i]() {
                DisplayLockGuard lock(self->display_);
                if (lock && self->visible_.load() && !self->session_.resting())
                    self->Strike(i);
            });
            return;
        }
    }
}
#endif

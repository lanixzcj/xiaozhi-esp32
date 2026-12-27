#include "live_face.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <string>

#include "application.h"
#include "live_face_sounds.h"

#ifndef LIVE_FACE_HOST
#include "device_state.h"
#endif

namespace {
constexpr uint32_t kPaper = 0xF6C7A1;
constexpr uint32_t kInk = 0x3B2F2A;
constexpr uint32_t kWhite = 0xFFFDF8;
constexpr uint32_t kBlush = 0xF4A0B0;
constexpr uint32_t kPaw = 0xE8B48A;
constexpr uint32_t kSpark = 0xF5C400;
constexpr uint32_t kMouth = 0xC45C6A;
constexpr int kRoot = 148;
constexpr int kEye = 28;
constexpr int kPupil = 12;

lv_obj_t* Shape(lv_obj_t* parent, int x, int y, int w, int h, uint32_t color, int radius) {
    auto obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

int ToyY(Display* display) { return display ? display->GetTopBarBottom() + 6 : 30; }
}  // namespace

LiveFace::LiveFace(Display* display, AccelSource* accel, std::function<bool()> home_busy)
    : display_(display), accel_(accel), home_busy_(std::move(home_busy)) {}

void LiveFace::Initialize() {
    if (ready_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;

    hit_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(hit_);
    lv_obj_set_pos(hit_, 0, 0);
    lv_obj_set_size(hit_, LiveFaceLogic::kScreenW, LiveFaceLogic::kScreenH);
    lv_obj_set_style_bg_opa(hit_, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(hit_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(hit_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(hit_, Event, LV_EVENT_SHORT_CLICKED, this);

    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, kRoot, kRoot);
    lv_obj_set_pos(root_, LiveFaceLogic::kHeadCx - kRoot / 2, LiveFaceLogic::kHeadCy - kRoot / 2);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);

    head_ = Shape(root_, 10, 10, 128, 128, kPaper, LV_RADIUS_CIRCLE);
    eye_[0] = Shape(root_, 40, 52, kEye, kEye, kWhite, LV_RADIUS_CIRCLE);
    eye_[1] = Shape(root_, 80, 52, kEye, kEye, kWhite, LV_RADIUS_CIRCLE);
    pupil_[0] = Shape(root_, 48, 60, kPupil, kPupil, kInk, LV_RADIUS_CIRCLE);
    pupil_[1] = Shape(root_, 88, 60, kPupil, kPupil, kInk, LV_RADIUS_CIRCLE);
    lid_[0] = Shape(root_, 40, 52, kEye, 8, kPaper, 4);
    lid_[1] = Shape(root_, 80, 52, kEye, 8, kPaper, 4);
    lv_obj_add_flag(lid_[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(lid_[1], LV_OBJ_FLAG_HIDDEN);
    mouth_ = Shape(root_, 58, 96, 32, 12, kMouth, 8);
    blush_[0] = Shape(root_, 28, 78, 18, 10, kBlush, 6);
    blush_[1] = Shape(root_, 102, 78, 18, 10, kBlush, 6);
    lv_obj_add_flag(blush_[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(blush_[1], LV_OBJ_FLAG_HIDDEN);
    spark_[0] = Shape(root_, 18, 36, 8, 8, kSpark, 2);
    spark_[1] = Shape(root_, 122, 36, 8, 8, kSpark, 2);
    spark_[2] = Shape(root_, 22, 108, 8, 8, kSpark, 2);
    spark_[3] = Shape(root_, 118, 108, 8, 8, kSpark, 2);
    for (auto* spark : spark_)
        lv_obj_add_flag(spark, LV_OBJ_FLAG_HIDDEN);
    paw_[0] = Shape(root_, 32, 46, 40, 32, kPaw, 14);
    paw_[1] = Shape(root_, 76, 46, 40, 32, kPaw, 14);
    lv_obj_set_style_border_width(paw_[0], 2, 0);
    lv_obj_set_style_border_width(paw_[1], 2, 0);
    lv_obj_set_style_border_color(paw_[0], lv_color_hex(0xC48A62), 0);
    lv_obj_set_style_border_color(paw_[1], lv_color_hex(0xC48A62), 0);
    lv_obj_add_flag(paw_[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(paw_[1], LV_OBJ_FLAG_HIDDEN);
    swirl_[0] = Shape(root_, 46, 58, 16, 16, kInk, LV_RADIUS_CIRCLE);
    swirl_[1] = Shape(root_, 86, 58, 16, 16, kInk, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(swirl_[0], LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(swirl_[1], LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(swirl_[0], 3, 0);
    lv_obj_set_style_border_width(swirl_[1], 3, 0);
    lv_obj_set_style_border_color(swirl_[0], lv_color_hex(kInk), 0);
    lv_obj_set_style_border_color(swirl_[1], lv_color_hex(kInk), 0);
    lv_obj_add_flag(swirl_[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(swirl_[1], LV_OBJ_FLAG_HIDDEN);

    auto* layer = lv_layer_top();
    const uint32_t children = lv_obj_get_child_cnt(layer);
    for (uint32_t i = 0; i < children; ++i) {
        auto* child = lv_obj_get_child(layer, i);
        if (child == hit_ || child == root_)
            continue;
        if (lv_obj_get_x(child) == kHomeToyX && lv_obj_get_width(child) == kHomeToyW &&
            lv_obj_get_height(child) == kHomeToyH)
            lv_obj_move_foreground(child);
    }

    ready_ = true;
    last_ms_ = lv_tick_get();
    next_blink_ms_ = last_ms_ + 2800;
    SetHomeVisible(true);
    Paint();

    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<LiveFace*>(lv_timer_get_user_data(timer));
            if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        50, this);
}

bool LiveFace::HomeBusy() const {
    if (home_busy_ && home_busy_())
        return true;
    return Application::GetInstance().IsLocalInteractionActive();
}

void LiveFace::HideStockFace() {
    if (display_)
        display_->SetStockFaceHidden(shown_);
}

void LiveFace::SetHomeVisible(bool visible) {
    if (!ready_)
        return;
    if (shown_ == visible)
        return;
    shown_ = visible;
    if (visible) {
        lv_obj_remove_flag(hit_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_HIDDEN);
        HideStockFace();
        tilt_.Reset();
        shake_.Reset();
    } else {
        lv_obj_add_flag(hit_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
        HideStockFace();
        peek_.Reset();
        mood_ = Mood::Idle;
    }
}

void LiveFace::Place(lv_obj_t* obj, int x, int y) {
    if (!obj)
        return;
    if (lv_obj_get_x(obj) == x && lv_obj_get_y(obj) == y)
        return;
    lv_obj_set_pos(obj, x, y);
}

void LiveFace::Paint() {
    if (!ready_ || !shown_)
        return;
    const int look_x = look_x_ + lean_x_;
    const int look_y = look_y_ + lean_y_;
    if (!paint_dirty_ && mood_ == drawn_mood_ && look_x == drawn_look_x_ &&
        look_y == drawn_look_y_ && lean_x_ == drawn_lean_x_ && lean_y_ == drawn_lean_y_)
        return;
    paint_dirty_ = false;
    drawn_mood_ = mood_;
    drawn_look_x_ = look_x;
    drawn_look_y_ = look_y;
    drawn_lean_x_ = lean_x_;
    drawn_lean_y_ = lean_y_;

    Place(root_, LiveFaceLogic::kHeadCx - kRoot / 2 + lean_x_,
          LiveFaceLogic::kHeadCy - kRoot / 2 + lean_y_);

    const bool hide = mood_ == Mood::Hide;
    const bool dizzy = mood_ == Mood::Dizzy;
    const bool blink = mood_ == Mood::Blink;
    const bool pet = mood_ == Mood::Pet;
    const bool nose = mood_ == Mood::Nose;
    const bool tickle = mood_ == Mood::Tickle;
    const bool reveal = mood_ == Mood::Reveal;
    const bool squint = pet || tickle;

    for (int i = 0; i < 2; ++i) {
        if (hide || dizzy) {
            lv_obj_add_flag(eye_[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(pupil_[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(lid_[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(eye_[i], LV_OBJ_FLAG_HIDDEN);
            if (blink || squint || nose) {
                lv_obj_add_flag(pupil_[i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_remove_flag(lid_[i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_size(eye_[i], nose ? 22 : kEye, nose ? 10 : (squint ? 10 : 8));
                Place(eye_[i], i == 0 ? (nose ? 44 : 40) : (nose ? 82 : 80),
                      nose ? 58 : (squint ? 60 : 62));
                Place(lid_[i], i == 0 ? (nose ? 44 : 40) : (nose ? 82 : 80), 60);
            } else {
                lv_obj_remove_flag(pupil_[i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(lid_[i], LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_size(eye_[i], kEye, reveal ? 32 : kEye);
                Place(eye_[i], i == 0 ? 40 : 80, reveal ? 48 : 52);
                Place(pupil_[i], (i == 0 ? 48 : 88) + look_x, (reveal ? 58 : 60) + look_y);
            }
        }
        if (hide)
            lv_obj_remove_flag(paw_[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(paw_[i], LV_OBJ_FLAG_HIDDEN);
        if (dizzy)
            lv_obj_remove_flag(swirl_[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(swirl_[i], LV_OBJ_FLAG_HIDDEN);
        if (pet || tickle || reveal)
            lv_obj_remove_flag(blush_[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(blush_[i], LV_OBJ_FLAG_HIDDEN);
    }

    if (nose) {
        lv_obj_set_size(mouth_, 22, 22);
        lv_obj_set_style_radius(mouth_, LV_RADIUS_CIRCLE, 0);
        Place(mouth_, 63, 90);
    } else if (reveal || pet || tickle) {
        lv_obj_set_size(mouth_, 40, 16);
        lv_obj_set_style_radius(mouth_, 10, 0);
        Place(mouth_, 54, 96);
    } else if (dizzy) {
        lv_obj_set_size(mouth_, 22, 10);
        lv_obj_set_style_radius(mouth_, 6, 0);
        Place(mouth_, 63, 100);
    } else {
        lv_obj_set_size(mouth_, 32, 12);
        lv_obj_set_style_radius(mouth_, 8, 0);
        Place(mouth_, 58, 96);
    }

    for (int i = 0; i < 4; ++i) {
        if (tickle || reveal)
            lv_obj_remove_flag(spark_[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(spark_[i], LV_OBJ_FLAG_HIDDEN);
    }
}

void LiveFace::PlayCue(int cue) {
    auto sound = live_face_sounds::Get(static_cast<live_face_sounds::Cue>(cue));
    Application::GetInstance().Schedule([sound]() {
        auto& app = Application::GetInstance();
#ifndef LIVE_FACE_HOST
        if (app.GetDeviceState() == kDeviceStateSpeaking ||
            app.GetDeviceState() == kDeviceStateNotifying)
            return;
#endif
        if (app.IsLocalInteractionActive())
            return;
        app.GetAudioService().ResetDecoder();
        app.PlayLocalInteractionSound(sound);
    });
}

void LiveFace::StartMood(Mood mood, uint32_t now, uint32_t hold_ms) {
    mood_ = mood;
    mood_until_ = now + hold_ms;
    paint_dirty_ = true;
    Paint();
}

void LiveFace::StartPeekHide(uint32_t now) {
    if (!peek_.StartHide(now))
        return;
    look_x_ = look_y_ = 0;
    StartMood(Mood::Hide, now, LiveFaceLogic::kPeekHideMs);
    PlayCue(static_cast<int>(live_face_sounds::Cue::Hide));
}

void LiveFace::StartPeekReveal(uint32_t now) {
    if (!peek_.Reveal(now))
        return;
    StartMood(Mood::Reveal, now, LiveFaceLogic::kPeekRevealMs);
    PlayCue(static_cast<int>(live_face_sounds::Cue::Reveal));
}

void LiveFace::HandleTap(int x, int y, uint32_t now) {
    if (!shown_ || HomeBusy())
        return;
    const int top = display_ ? display_->GetTopBarBottom() : 24;
    const auto zone = LiveFaceLogic::HitZone(x, y, top, ToyY(display_));
    if (zone == LiveFaceLogic::Zone::Ignore)
        return;
    if (peek_.state() == LiveFaceLogic::PeekState::Hiding) {
        StartPeekReveal(now);
        return;
    }
    if (peek_.state() == LiveFaceLogic::PeekState::Revealing)
        return;
    if (mood_ == Mood::Dizzy) {
        StartMood(Mood::Pet, now, 900);
        return;
    }
    if (zone == LiveFaceLogic::Zone::Look) {
        look_x_ = x < LiveFaceLogic::kHeadCx ? -5 : 5;
        look_y_ = y < LiveFaceLogic::kHeadCy ? -4 : 4;
        StartMood(Mood::Look, now, LiveFaceLogic::kLookHoldMs);
        return;
    }
    if (last_touch_ms_ != 0 && uint32_t(now - last_touch_ms_) < LiveFaceLogic::kTouchCooldownMs)
        return;
    last_touch_ms_ = now;
    if (zone == LiveFaceLogic::Zone::Head) {
        StartMood(Mood::Pet, now, 1100);
        PlayCue(static_cast<int>(live_face_sounds::Cue::Giggle));
    } else if (zone == LiveFaceLogic::Zone::Nose) {
        StartMood(Mood::Nose, now, 900);
        PlayCue(static_cast<int>(live_face_sounds::Cue::Sneeze));
    } else {
        StartMood(Mood::Tickle, now, 1100);
        PlayCue(static_cast<int>(live_face_sounds::Cue::Giggle));
    }
}

void LiveFace::HandleSpeech(const char* text, uint32_t now) {
    if (!shown_ || HomeBusy())
        return;
    const auto phrase = LiveFaceLogic::MatchPeekPhrase(text);
    if (!keywords_.Accept(phrase, text, now))
        return;
    if (phrase == LiveFaceLogic::PeekPhrase::Hide)
        StartPeekHide(now);
    else if (phrase == LiveFaceLogic::PeekPhrase::Reveal)
        StartPeekReveal(now);
}

void LiveFace::Tick(uint32_t now) {
    last_ms_ = now;
    if (peek_.Tick(now)) {
        StartMood(Mood::Idle, now, 0);
        next_blink_ms_ = now + 2400;
    } else if (peek_.state() == LiveFaceLogic::PeekState::Revealing && mood_ != Mood::Reveal) {
        StartMood(Mood::Reveal, now, LiveFaceLogic::kPeekRevealMs);
        PlayCue(static_cast<int>(live_face_sounds::Cue::Reveal));
    } else if (peek_.state() == LiveFaceLogic::PeekState::Idle && mood_until_ != 0 &&
               now >= mood_until_ && mood_ != Mood::Idle) {
        mood_ = Mood::Idle;
        look_x_ = look_y_ = 0;
        mood_until_ = 0;
        paint_dirty_ = true;
        next_blink_ms_ = now + 2600;
    }

    if (peek_.state() == LiveFaceLogic::PeekState::Idle && mood_ == Mood::Idle &&
        now >= next_blink_ms_) {
        StartMood(Mood::Blink, now, LiveFaceLogic::kBlinkHoldMs);
        next_blink_ms_ = now + 3200;
    }
    Paint();
}

void LiveFace::Poll() {
    if (!ready_)
        return;
    DisplayLockGuard lock(display_);
    if (!lock)
        return;
    SetHomeVisible(!HomeBusy());
    if (!shown_)
        return;
    HideStockFace();

    const uint32_t now = lv_tick_get();
    if (accel_ && accel_->available()) {
        int pull_x = 0;
        int pull_y = 0;
        if (tilt_.Read(accel_, pull_x, pull_y) && tilt_.ready()) {
            const int lean_x = LiveFaceLogic::LeanPixels(pull_x);
            const int lean_y = LiveFaceLogic::LeanPixels(pull_y);
            if (lean_x != lean_x_ || lean_y != lean_y_) {
                lean_x_ = lean_x;
                lean_y_ = lean_y;
                paint_dirty_ = true;
            }
        }
        int16_t ax = 0, ay = 0, az = 0;
        if (accel_->ReadAccel(ax, ay, az) && shake_.Feed(ax, ay, az, now) &&
            peek_.state() == LiveFaceLogic::PeekState::Idle) {
            if (mood_ == Mood::Dizzy) {
                StartMood(Mood::Pet, now, 900);
            } else {
                StartMood(Mood::Dizzy, now, LiveFaceLogic::kDizzyMs);
                PlayCue(static_cast<int>(live_face_sounds::Cue::Dizzy));
            }
        }
    }
    Tick(now);
}

void LiveFace::OnSpokenText(const char* role, const char* text) {
    (void)role;
    if (!text)
        return;
    Application::GetInstance().Schedule([this, message = std::string(text)]() {
        DisplayLockGuard lock(display_);
        if (!lock)
            return;
        HandleSpeech(message.c_str(), lv_tick_get());
    });
}

void LiveFace::RequestPeekaboo() {
    Application::GetInstance().Schedule([this]() {
        DisplayLockGuard lock(display_);
        if (!lock || !shown_ || HomeBusy())
            return;
        StartPeekHide(lv_tick_get());
    });
}

void LiveFace::Event(lv_event_t* event) {
    auto* self = static_cast<LiveFace*>(lv_event_get_user_data(event));
    if (!self || lv_event_get_code(event) != LV_EVENT_SHORT_CLICKED)
        return;
    auto* input = lv_event_get_indev(event);
    lv_point_t point{LiveFaceLogic::kHeadCx, LiveFaceLogic::kHeadCy};
    if (input)
        lv_indev_get_point(input, &point);
    Application::GetInstance().Schedule([self, point]() {
        DisplayLockGuard lock(self->display_);
        if (!lock)
            return;
        self->HandleTap(point.x, point.y, lv_tick_get());
    });
}

void LiveFace::DebugTap(int x, int y) { HandleTap(x, y, lv_tick_get()); }

void LiveFace::DebugShake() {
    const uint32_t now = lv_tick_get();
    if (mood_ == Mood::Dizzy)
        StartMood(Mood::Pet, now, 900);
    else
        StartMood(Mood::Dizzy, now, LiveFaceLogic::kDizzyMs);
}

void LiveFace::DebugSetLean(int lean_x, int lean_y) {
    lean_x_ = lean_x;
    lean_y_ = lean_y;
    paint_dirty_ = true;
    Paint();
}

void LiveFace::DebugTick(uint32_t now) { Tick(now); }

void LiveFace::DebugShowIdle() {
    peek_.Reset();
    mood_ = Mood::Idle;
    look_x_ = look_y_ = lean_x_ = lean_y_ = 0;
    paint_dirty_ = true;
    Paint();
}
#endif

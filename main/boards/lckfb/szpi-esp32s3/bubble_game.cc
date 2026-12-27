#include "bubble_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cmath>
#include <cstring>
#include "application.h"
#include "gentle_alloc.h"
#include "gentle_play_sounds.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xEAF6FF;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kTint[BubbleGame::kBubbles] = {0xF4A8C8, 0xF0D56A, 0x7EC4EA, 0xC3A8EA, 0x8ED4A4};
constexpr float kSizes[BubbleGame::kBubbles] = {66, 58, 70, 54, 62};
constexpr uint32_t kSwellMs = 60;
constexpr uint32_t kBurstMs = 280;
constexpr uint32_t kRespawnMs = 180;

uint16_t Rgb565(uint32_t hex) {
    const uint8_t r = (hex >> 16) & 0xFF;
    const uint8_t g = (hex >> 8) & 0xFF;
    const uint8_t b = hex & 0xFF;
    return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

int Clamp8(int value) { return value < 0 ? 0 : (value > 255 ? 255 : value); }

uint32_t Mix(uint32_t a, uint32_t b, int amount) {
    amount = Clamp8(amount);
    const int ia = 255 - amount;
    const int r = ((((a >> 16) & 255) * ia) + (((b >> 16) & 255) * amount)) / 255;
    const int g = ((((a >> 8) & 255) * ia) + (((b >> 8) & 255) * amount)) / 255;
    const int bl = (((a & 255) * ia) + ((b & 255) * amount)) / 255;
    return (uint32_t(Clamp8(r)) << 16) | (uint32_t(Clamp8(g)) << 8) | uint32_t(Clamp8(bl));
}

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

void BubbleGame::PaintSprite(int index, int size) {
    auto* pixels = sprite_[index];
    if (!pixels)
        return;
    const int stride = kSprite;
    auto* color = reinterpret_cast<uint16_t*>(pixels);
    auto* alpha = pixels + kSprite * kSprite * 2;
    std::memset(pixels, 0, kSprite * kSprite * 3);
    const float radius = size * 0.5f - 1.5f;
    const float cx = kSprite * 0.5f;
    const float cy = kSprite * 0.5f;
    const uint32_t tint = body_[index].color;
    for (int y = 0; y < kSprite; ++y) {
        for (int x = 0; x < kSprite; ++x) {
            const float dx = x + 0.5f - cx;
            const float dy = y + 0.5f - cy;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist > radius)
                continue;
            const float edge = std::max(0.f, (dist - (radius - 5.5f)) / 5.5f);
            const float angle = std::atan2(dy, dx);
            const uint32_t iris =
                Mix(0xFF8AD4, 0x7EE7FF, int((std::sin(angle * 2.f) + 1.f) * 90.f));
            uint32_t body = Mix(kPaper, tint, 78);
            body = Mix(body, 0xFFFFFF, Clamp8(int((1.f - dist / radius) * 36.f)));
            uint32_t pixel = Mix(body, iris, Clamp8(int(edge * 235.f)));
            if (edge > 0.55f)
                pixel = Mix(pixel, 0xFFFFFF, Clamp8(int((edge - 0.55f) * 180.f)));
            const float hx = dx + radius * 0.32f;
            const float hy = dy + radius * 0.34f;
            if (hx * hx / 42.f + hy * hy / 22.f < 1.f)
                pixel = Mix(pixel, 0xFFFFFF, 200);
            const float sx = dx - radius * 0.28f;
            const float sy = dy - radius * 0.22f;
            if (sx * sx + sy * sy < 10.f)
                pixel = Mix(pixel, 0xFFFFFF, 150);
            color[y * stride + x] = Rgb565(pixel);
            alpha[y * stride + x] = dist > radius - 0.6f ? uint8_t(180) : 255;
        }
    }
    image_[index].header.magic = LV_IMAGE_HEADER_MAGIC;
    image_[index].header.cf = LV_COLOR_FORMAT_RGB565A8;
    image_[index].header.w = kSprite;
    image_[index].header.h = kSprite;
    image_[index].header.stride = kSprite * 2;
    image_[index].data_size = kSprite * kSprite * 3;
    image_[index].data = pixels;
    if (bubbles_[index]) {
        lv_image_set_src(bubbles_[index], nullptr);
        lv_image_set_src(bubbles_[index], &image_[index]);
        lv_obj_invalidate(bubbles_[index]);
    }
    body_[index].drawn_size = size;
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
        sprite_[i] = static_cast<uint8_t*>(GentleAlloc(kSprite * kSprite * 3));
        body_[i].color = kTint[i];
        auto bubble = lv_image_create(panel_);
        lv_obj_add_flag(bubble, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);
        bubbles_[i] = bubble;
        PaintSprite(i, int(kSizes[i]));
    }
    for (int i = 0; i < kDrops; ++i) {
        drops_[i] = Box(panel_, -16, -16, 6, 6, 0xFFFFFF);
        lv_obj_set_style_radius(drops_[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_add_flag(drops_[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(drops_[i], LV_OBJ_FLAG_CLICKABLE);
    }
    ring_ = lv_obj_create(panel_);
    lv_obj_remove_style_all(ring_);
    lv_obj_set_style_radius(ring_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(ring_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ring_, 2, 0);
    lv_obj_set_style_border_color(ring_, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_opa(ring_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(ring_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ring_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(ring_, -40, -40);
    lv_obj_set_size(ring_, 22, 22);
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
    bubble.color = kTint[index];
    for (int attempt = 0; attempt < 24; ++attempt) {
        bubble.x = float(8 + NextRand() % uint32_t(320 - kSprite - 8));
        bubble.y = float(48 + NextRand() % uint32_t(240 - kSprite - 52));
        bool clear = true;
        for (int other = 0; other < kBubbles; ++other) {
            if (other == index || !body_[other].alive)
                continue;
            const float dx = bubble.x - body_[other].x;
            const float dy = bubble.y - body_[other].y;
            if (dx * dx + dy * dy < 58.f * 58.f)
                clear = false;
        }
        if (clear)
            break;
    }
    const int speed_x = int(NextRand() % 7) - 3;
    const int speed_y = int(NextRand() % 5) - 2;
    bubble.vx = float(speed_x) * 3.2f;
    bubble.vy = float(speed_y) * 2.8f;
    bubble.alive = true;
    bubble.phase = Phase::Drift;
    bubble.phase_at = now;
    bubble.respawn_at = now;
    bubble.drawn_x = -1;
    bubble.drawn_y = -1;
    PaintSprite(index, int(bubble.size));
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

void BubbleGame::HideBurst() {
    for (auto* drop : drops_) {
        lv_obj_add_flag(drop, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(drop, -16, -16);
    }
    lv_obj_add_flag(ring_, LV_OBJ_FLAG_HIDDEN);
    burst_ = -1;
    ring_drawn_ = 0;
}

void BubbleGame::BeginBurst(int index, uint32_t now) {
    auto& bubble = body_[index];
    burst_ = index;
    bubble.phase = Phase::Burst;
    bubble.phase_at = now;
    bubble.alive = false;
    lv_obj_add_flag(bubbles_[index], LV_OBJ_FLAG_HIDDEN);
    bubble.drawn_x = -1;
    bubble.drawn_y = -1;
    const float cx = bubble.x + kSprite * 0.5f;
    const float cy = bubble.y + kSprite * 0.5f;
    ring_x_ = cx;
    ring_y_ = cy;
    const int ring = int(bubble.size) + 4;
    lv_obj_set_size(ring_, ring, ring);
    lv_obj_set_pos(ring_, int(cx - ring / 2), int(cy - ring / 2));
    ring_drawn_ = ring;
    lv_obj_remove_flag(ring_, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < kDrops; ++i) {
        const float angle = float(i) * 6.2832f / float(kDrops);
        const int size = (i % 2) ? 5 : 7;
        drop_x_[i] = cx;
        drop_y_[i] = cy;
        drop_vx_[i] = std::cos(angle) * 150.f;
        drop_vy_[i] = std::sin(angle) * 150.f;
        const int x = int(cx + std::cos(angle) * (bubble.size * 0.72f) - size / 2);
        const int y = int(cy + std::sin(angle) * (bubble.size * 0.72f) - size / 2);
        drop_drawn_x_[i] = x;
        drop_drawn_y_[i] = y;
        lv_obj_set_size(drops_[i], size, size);
        lv_obj_set_pos(drops_[i], x, y);
        lv_obj_set_style_bg_color(drops_[i], lv_color_hex(i % 2 ? 0xFFFFFF : bubble.color), 0);
        lv_obj_remove_flag(drops_[i], LV_OBJ_FLAG_HIDDEN);
    }
}

void BubbleGame::StepBurst(uint32_t now) {
    if (burst_ < 0)
        return;
    const uint32_t elapsed = now - body_[burst_].phase_at;
    if (elapsed >= kBurstMs) {
        body_[burst_].respawn_at = now + kRespawnMs;
        HideBurst();
        return;
    }
    const float t = elapsed / 1000.f;
    if (elapsed > 100) {
        lv_obj_add_flag(ring_, LV_OBJ_FLAG_HIDDEN);
    } else {
        const int ring = int(body_[burst_].size) + 4 + int(elapsed / 8);
        if (ring != ring_drawn_) {
            ring_drawn_ = ring;
            lv_obj_set_size(ring_, ring, ring);
            lv_obj_set_pos(ring_, int(ring_x_ - ring / 2), int(ring_y_ - ring / 2));
        }
    }
    const int drop_size = elapsed > 160 ? 3 : (elapsed > 70 ? 4 : 6);
    for (int i = 0; i < kDrops; ++i) {
        const float reach = body_[burst_].size * 0.62f + 150.f * t;
        const float angle = float(i) * 6.2832f / float(kDrops);
        const int x = int(drop_x_[i] + std::cos(angle) * reach - drop_size / 2);
        const int y = int(drop_y_[i] + std::sin(angle) * reach - drop_size / 2);
        if (x == drop_drawn_x_[i] && y == drop_drawn_y_[i] &&
            lv_obj_get_width(drops_[i]) == drop_size)
            continue;
        drop_drawn_x_[i] = x;
        drop_drawn_y_[i] = y;
        lv_obj_set_size(drops_[i], drop_size, drop_size);
        lv_obj_set_pos(drops_[i], x, y);
    }
}

void BubbleGame::Pop(int index, uint32_t now) {
    auto& bubble = body_[index];
    if (!bubble.alive || bubble.phase != Phase::Drift)
        return;
    bubble.phase = Phase::Swell;
    bubble.phase_at = now;
    PaintSprite(index, std::min(kSprite - 2, int(bubble.size) + 10));
    auto& app = Application::GetInstance();
    // Local sounds are accepted only on the main task. LVGL clicks arrive on the
    // display task, so the caller schedules Pop() before this runs.
    app.GetAudioService().ResetDecoder();
    app.PlayLocalInteractionSound(gentle_play_sounds::Get(gentle_play_sounds::Cue::Pop));
}

void BubbleGame::ShowRest(bool rest) {
    if (rest) {
        HideBurst();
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
    HideBurst();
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
    HideBurst();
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
    HideBurst();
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
    StepBurst(now);
    if (dt <= 0.f)
        return;
    if (dt > 0.08f)
        dt = 0.08f;
    if (burst_ < 0 && empty_ripple_until_ && now >= empty_ripple_until_) {
        lv_obj_add_flag(ring_, LV_OBJ_FLAG_HIDDEN);
        empty_ripple_until_ = 0;
    }
    for (int i = 0; i < kBubbles; ++i) {
        auto& bubble = body_[i];
        if (bubble.phase == Phase::Swell) {
            if (now - bubble.phase_at >= kSwellMs)
                BeginBurst(i, now);
            continue;
        }
        if (burst_ >= 0)
            continue;
        if (!bubble.alive) {
            if (burst_ < 0 && now >= bubble.respawn_at)
                Spawn(i, now);
            continue;
        }
        bubble.vx += (pull_x / 1000.f) * 70.f * dt;
        bubble.vy += (pull_y / 1000.f) * 70.f * dt;
        bubble.vx += std::sin((now + i * 400) / 900.f) * 1.4f * dt;
        bubble.vy += std::cos((now + i * 250) / 1100.f) * 1.1f * dt;
        bubble.vx *= 0.997f;
        bubble.vy *= 0.997f;
        bubble.x += bubble.vx * dt;
        bubble.y += bubble.vy * dt;
        const float max_x = 320.f - kSprite - 2.f;
        const float max_y = 236.f - kSprite;
        if (bubble.x < 2.f) {
            bubble.x = 2.f;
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
    for (int i = 0; i < kBubbles; ++i) {
        if (target == self->bubbles_[i]) {
            const uint32_t generation = self->generation_;
            Application::GetInstance().Schedule([self, i, generation]() {
                if (generation != self->generation_ || !self->visible_.load() ||
                    self->session_.resting())
                    return;
                DisplayLockGuard lock(self->display_);
                if (!lock)
                    return;
                self->Pop(i, lv_tick_get());
            });
            return;
        }
    }
    if (target == self->panel_) {
        auto input = lv_event_get_indev(event);
        lv_point_t point{160, 120};
        if (input)
            lv_indev_get_point(input, &point);
        const uint32_t generation = self->generation_;
        Application::GetInstance().Schedule([self, generation, point]() {
            if (generation != self->generation_ || !self->visible_.load() ||
                self->session_.resting())
                return;
            DisplayLockGuard lock(self->display_);
            if (!lock)
                return;
            auto& app = Application::GetInstance();
            app.GetAudioService().ResetDecoder();
            app.PlayLocalInteractionSound(gentle_play_sounds::Get(gentle_play_sounds::Cue::Ripple));
            if (self->burst_ < 0) {
                lv_obj_remove_flag(self->ring_, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_size(self->ring_, 22, 22);
                lv_obj_set_pos(self->ring_, point.x - 11, point.y - 11);
                self->ring_drawn_ = 22;
                self->empty_ripple_until_ = lv_tick_get() + 240;
            }
        });
    }
}
#endif

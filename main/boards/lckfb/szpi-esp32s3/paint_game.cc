#include "paint_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cstring>
#include "application.h"
#include "gentle_alloc.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kSwatch[PaintGame::kColors] = {0xE23B3B, 0xF5C400, 0x2E7BD6, 0x3FAE5A, 0xF08A24};
constexpr int kCanvasY = 46;
constexpr int kBrush = 11;

uint16_t Rgb565(uint32_t hex) {
    const uint8_t r = (hex >> 16) & 0xFF;
    const uint8_t g = (hex >> 8) & 0xFF;
    const uint8_t b = hex & 0xFF;
    return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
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

PaintGame::PaintGame(Display* display) : display_(display) {}

void PaintGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    stride_ = lv_draw_buf_width_to_stride(kCanvasW, LV_COLOR_FORMAT_RGB565);
    pixels_ = static_cast<uint16_t*>(GentleAlloc(stride_ * kCanvasH));
    if (!pixels_)
        return;
    entry_ = Button(lv_layer_top(), "涂鸦", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    canvas_ = lv_canvas_create(panel_);
    lv_canvas_set_buffer(canvas_, pixels_, kCanvasW, kCanvasH, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas_, 0, kCanvasY);
    lv_obj_add_flag(canvas_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(canvas_, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i < kColors; ++i) {
        swatches_[i] = Box(panel_, 8 + i * 62, 206, 56, 30, kSwatch[i]);
        lv_obj_set_style_radius(swatches_[i], 10, 0);
        lv_obj_add_flag(swatches_[i], LV_OBJ_FLAG_CLICKABLE);
    }
    clear_ = Button(panel_, "长按清空", 88, 4, 120, 38);
    back_ = Button(panel_, "返回", 236, 4, 72, 38);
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
    lv_obj_add_event_cb(entry_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(canvas_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(clear_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(back_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(restart_, Event, LV_EVENT_ALL, this);
    for (auto* swatch : swatches_)
        lv_obj_add_event_cb(swatch, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    ClearCanvas();
    SelectColor(0);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<PaintGame*>(lv_timer_get_user_data(timer));
            if (!self->visible_.load()) {
                self->UpdateEntryPosition();
            } else if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        100, this);
}

void PaintGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 1, 0); }

void PaintGame::ClearCanvas() {
    if (!pixels_)
        return;
    const uint16_t paper = Rgb565(kPaper);
    for (int y = 0; y < kCanvasH; ++y) {
        auto* row = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(pixels_) + y * stride_);
        for (int x = 0; x < kCanvasW; ++x)
            row[x] = paper;
    }
    has_ink_ = false;
    if (canvas_)
        lv_obj_invalidate(canvas_);
}

void PaintGame::SelectColor(int index) {
    color_ = std::clamp(index, 0, kColors - 1);
    for (int i = 0; i < kColors; ++i) {
        lv_obj_set_style_outline_width(swatches_[i], i == color_ ? 3 : 0, 0);
        lv_obj_set_style_outline_color(swatches_[i], lv_color_hex(0x41382F), 0);
    }
}

void PaintGame::Stamp(int x, int y) {
    if (!pixels_)
        return;
    const uint16_t ink = Rgb565(kSwatch[color_]);
    for (int dy = -kBrush; dy <= kBrush; ++dy) {
        const int py = y + dy;
        if (py < 0 || py >= kCanvasH)
            continue;
        auto* row = reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(pixels_) + py * stride_);
        for (int dx = -kBrush; dx <= kBrush; ++dx) {
            const int px = x + dx;
            if (px < 0 || px >= kCanvasW)
                continue;
            if (dx * dx + dy * dy <= kBrush * kBrush)
                row[px] = ink;
        }
    }
    has_ink_ = true;
}

void PaintGame::Stroke(lv_point_t point, bool start) {
    const int x = point.x;
    const int y = point.y - kCanvasY;
    if (start) {
        last_ = {x, y};
        Stamp(x, y);
        lv_obj_invalidate(canvas_);
        return;
    }
    const int dx = x - last_.x;
    const int dy = y - last_.y;
    const int steps = std::max(1, std::max(std::abs(dx), std::abs(dy)));
    for (int i = 1; i <= steps; ++i)
        Stamp(last_.x + dx * i / steps, last_.y + dy * i / steps);
    last_ = {x, y};
    lv_obj_invalidate(canvas_);
}

void PaintGame::ShowRest(bool rest) {
    if (rest) {
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void PaintGame::Enter() {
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
    drawing_ = false;
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void PaintGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void PaintGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void PaintGame::Exit() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    ++generation_;
    session_.Close();
    drawing_ = false;
    visible_.store(false);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    UpdateEntryPosition();
    RevealHomeEntry(entry_);
    Application::GetInstance().EndLocalInteraction();
}

void PaintGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void PaintGame::Poll() {
    auto& app = Application::GetInstance();
    if (!app.IsLocalInteractionActive()) {
        Exit();
        return;
    }
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    if (session_.Tick(lv_tick_get()))
        ShowRest(true);
}

void PaintGame::Event(lv_event_t* event) {
    auto* self = static_cast<PaintGame*>(lv_event_get_user_data(event));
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
    if (target == self->clear_) {
        if (code == LV_EVENT_PRESSED) {
            self->clear_pressed_ = true;
            self->clear_pressed_at_ = lv_tick_get();
        } else if (code == LV_EVENT_PRESS_LOST) {
            self->clear_pressed_ = false;
        } else if (code == LV_EVENT_RELEASED) {
            const bool clear = self->clear_pressed_ &&
                               uint32_t(lv_tick_get() - self->clear_pressed_at_) >= kClearHoldMs;
            self->clear_pressed_ = false;
            if (clear && self->visible_.load() && !self->session_.resting()) {
                Application::GetInstance().Schedule([self]() {
                    DisplayLockGuard lock(self->display_);
                    if (lock && self->visible_.load())
                        self->ClearCanvas();
                });
            }
        }
        return;
    }
    if (!self->visible_.load() || self->session_.resting())
        return;
    for (int i = 0; i < kColors; ++i) {
        if (target == self->swatches_[i] && code == LV_EVENT_SHORT_CLICKED) {
            self->SelectColor(i);
            return;
        }
    }
    if (target != self->canvas_)
        return;
    auto input = lv_event_get_indev(event);
    lv_point_t point{};
    if (input)
        lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
        self->drawing_ = true;
        self->Stroke(point, true);
    } else if (code == LV_EVENT_PRESSING && self->drawing_) {
        self->Stroke(point, false);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->drawing_ = false;
    }
}
#endif

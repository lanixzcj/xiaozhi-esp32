#include "block_stack_game.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cmath>
#include <cstring>

#include "application.h"
#include "block_stack_logic.h"
#include "block_stack_sounds.h"
#include "gentle_alloc.h"

LV_FONT_DECLARE(animal_game_font);

namespace {
constexpr uint32_t kPaper = 0xFFF8EA;
constexpr uint32_t kInk = 0x41382F;
constexpr uint32_t kColor[BlockStackGame::kBlocks] = {0xF08A6A, 0x6CB4E8, 0xF0C84A, 0x7DCAA0,
                                                      0xC9A0E8};
constexpr int kW[BlockStackGame::kBlocks] = {104, 62, 78, 90, 112};
constexpr int kH[BlockStackGame::kBlocks] = {40, 50, 46, 46, 36};
constexpr int kGroundY = 188;

uint16_t Rgb565(uint32_t hex) {
    const uint8_t r = (hex >> 16) & 0xFF;
    const uint8_t g = (hex >> 8) & 0xFF;
    const uint8_t b = hex & 0xFF;
    return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

int Clamp8(int value) { return value < 0 ? 0 : (value > 255 ? 255 : value); }

float Clamp01(float value) { return value < 0.f ? 0.f : (value > 1.f ? 1.f : value); }

void Stamp(uint8_t* pixels, int w, int h, int x, int y, uint32_t color, float cover) {
    if (!pixels || cover <= 0.f || x < 0 || y < 0 || x >= w || y >= h)
        return;
    auto* rgb = reinterpret_cast<uint16_t*>(pixels);
    auto* alpha = pixels + w * h * 2;
    const int i = y * w + x;
    const int add = Clamp8(int(cover * 255.f + 0.5f));
    if (add <= 0)
        return;
    rgb[i] = Rgb565(color);
    alpha[i] = uint8_t(std::max(int(alpha[i]), add));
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

void BuildBlock(BlockStackGame* unused, uint8_t*& pixels, lv_image_dsc_t& image, int w, int h,
                int shape, uint32_t color) {
    (void)unused;
    pixels = static_cast<uint8_t*>(GentleAlloc(size_t(w * h * 3)));
    std::memset(pixels, 0, size_t(w * h * 3));
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565A8;
    image.header.w = w;
    image.header.h = h;
    image.header.stride = w * 2;
    image.data_size = w * h * 3;
    image.data = pixels;
    const uint32_t edge = 0x8A6238;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float cover = 0.f;
            if (shape == 2) {
                const float t = float(y) / float(h - 1);
                const float half = 4.f + t * (w * 0.5f - 6.f);
                const float dx = std::fabs(x + 0.5f - w * 0.5f);
                cover = Clamp01(half - dx + 0.5f);
            } else if (shape == 3) {
                const float nx = (x + 0.5f - w * 0.5f) / (w * 0.46f);
                const float ny = (y + 0.5f - h * 0.72f) / (h * 0.70f);
                const float outer = std::sqrt(nx * nx + ny * ny);
                const float ix = (x + 0.5f - w * 0.5f) / (w * 0.22f);
                const float iy = (y + 0.5f - h * 0.78f) / (h * 0.42f);
                const float inner = std::sqrt(ix * ix + iy * iy);
                const bool body = y > h * 0.28f || outer < 1.f;
                cover = body && !(inner < 1.f && y > h * 0.42f) ? 1.f : 0.f;
                if (y >= h - 2)
                    cover = 1.f;
            } else {
                const float rx = 8.f;
                const float cx = std::min(std::max(float(x) + 0.5f, rx), float(w) - rx);
                const float cy = std::min(std::max(float(y) + 0.5f, rx), float(h) - rx);
                const float dx = float(x) + 0.5f - cx;
                const float dy = float(y) + 0.5f - cy;
                cover = Clamp01(rx - std::sqrt(dx * dx + dy * dy) + 0.5f);
            }
            if (cover <= 0.f)
                continue;
            const bool rim = x < 2 || y < 2 || x >= w - 2 || y >= h - 2;
            Stamp(pixels, w, h, x, y, rim ? edge : color, cover);
            if (!rim && y < 6)
                Stamp(pixels, w, h, x, y, 0xFFF4D8, cover * 0.35f);
        }
    }
}
}  // namespace

BlockStackGame::BlockStackGame(Display* display) : display_(display) {}

void BlockStackGame::BuildSprites() {
    for (int i = 0; i < kBlocks; ++i) {
        sprites_[i].w = kW[i];
        sprites_[i].h = kH[i];
        BuildBlock(nullptr, sprites_[i].pixels, sprites_[i].image, kW[i], kH[i],
                   i == 2 ? 2 : (i == 3 ? 3 : 1), kColor[i]);
    }
}

void BlockStackGame::Initialize() {
    if (entry_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;
    BuildSprites();
    entry_ = Button(lv_layer_top(), "积木", 164, 4, 72, 38);
    lv_obj_set_style_text_font(entry_, &animal_game_font, 0);
    UpdateEntryPosition();
    panel_ = Box(lv_layer_top(), 0, 0, 320, 240, kPaper);
    lv_obj_set_style_text_font(panel_, &animal_game_font, 0);
    ground_ = Box(panel_, 78, kGroundY, 164, 12, 0xE2C48A);
    lv_obj_set_style_radius(ground_, 6, 0);
    lv_obj_remove_flag(ground_, LV_OBJ_FLAG_CLICKABLE);
    const int tray_x[kBlocks] = {4, 252, 6, 224, 104};
    const int tray_y[kBlocks] = {54, 52, 122, 120, 202};
    for (int i = 0; i < kBlocks; ++i) {
        tray_x_[i] = tray_x[i];
        tray_y_[i] = tray_y[i];
        blocks_[i] = lv_image_create(panel_);
        lv_image_set_src(blocks_[i], &sprites_[i].image);
        lv_obj_set_pos(blocks_[i], tray_x_[i], tray_y_[i]);
        lv_obj_add_flag(blocks_[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(blocks_[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(blocks_[i], Event, LV_EVENT_ALL, this);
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
    lv_obj_add_event_cb(back_, Event, LV_EVENT_ALL, this);
    lv_obj_add_event_cb(restart_, Event, LV_EVENT_ALL, this);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(
        [](lv_timer_t* timer) {
            auto* self = static_cast<BlockStackGame*>(lv_timer_get_user_data(timer));
            if (!self->visible_.load()) {
                self->UpdateEntryPosition();
            } else if (!self->poll_pending_.exchange(true)) {
                Application::GetInstance().Schedule([self]() {
                    self->Poll();
                    self->poll_pending_.store(false);
                });
            }
        },
        50, this);
}

void BlockStackGame::UpdateEntryPosition() { PositionHomeEntry(entry_, display_, 4, 0); }

void BlockStackGame::ResetBlocks() {
    stacked_ = 0;
    drag_ = -1;
    wobble_offset_ = 0;
    wobble_started_ = 0;
    for (int i = 0; i < kBlocks; ++i) {
        stack_[i] = -1;
        if (blocks_[i])
            lv_obj_set_pos(blocks_[i], tray_x_[i], tray_y_[i]);
    }
}

void BlockStackGame::LayoutStack() {
    int y = kGroundY;
    for (int i = 0; i < stacked_; ++i) {
        const int index = stack_[i];
        y -= sprites_[index].h - 2;
        const int lean = stacked_ <= 1 ? wobble_offset_ : (wobble_offset_ * (i + 1)) / stacked_;
        const int x = BlockStackLogic::kCenterX - sprites_[index].w / 2 + lean;
        if (blocks_[index])
            lv_obj_set_pos(blocks_[index], x, y);
    }
}

void BlockStackGame::ReturnBlock(int index) {
    if (index < 0 || index >= kBlocks || !blocks_[index])
        return;
    lv_obj_set_pos(blocks_[index], tray_x_[index], tray_y_[index]);
}

void BlockStackGame::PlayPlace() {
    Application::GetInstance().Schedule([]() {
        auto& app = Application::GetInstance();
        if (!app.IsLocalInteractionActive())
            return;
        app.GetAudioService().ResetDecoder();
        app.PlayLocalInteractionSound(block_stack_sounds::Place());
    });
}

void BlockStackGame::PlaceBlock(int index, int offset) {
    if (index < 0 || index >= kBlocks)
        return;
    for (int i = 0; i < stacked_; ++i) {
        if (stack_[i] == index)
            return;
    }
    if (stacked_ >= BlockStackLogic::kMaxStack) {
        const int oldest = stack_[0];
        for (int i = 1; i < stacked_; ++i)
            stack_[i - 1] = stack_[i];
        --stacked_;
        ReturnBlock(oldest);
    }
    stack_[stacked_++] = index;
    wobble_offset_ = BlockStackLogic::ClampOffset(offset);
    wobble_started_ = wobble_offset_ == 0 ? 0 : lv_tick_get();
    LayoutStack();
    PlayPlace();
}

void BlockStackGame::ShowRest(bool rest) {
    if (rest) {
        lv_obj_remove_flag(rest_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(rest_);
        lv_obj_move_foreground(back_);
    } else {
        lv_obj_add_flag(rest_, LV_OBJ_FLAG_HIDDEN);
    }
}

void BlockStackGame::Enter() {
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
    ResetBlocks();
    visible_.store(true);
    lv_obj_add_flag(entry_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(panel_);
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void BlockStackGame::RequestEnter() {
    Application::GetInstance().Schedule([this]() { Enter(); });
}

void BlockStackGame::RequestExit() {
    Application::GetInstance().Schedule([this]() { Exit(); });
}

void BlockStackGame::Exit() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load())
        return;
    ++generation_;
    session_.Close();
    drag_ = -1;
    visible_.store(false);
    lv_obj_add_flag(panel_, LV_OBJ_FLAG_HIDDEN);
    UpdateEntryPosition();
    RevealHomeEntry(entry_);
    Application::GetInstance().EndLocalInteraction();
}

void BlockStackGame::Restart() {
    DisplayLockGuard lock(display_);
    if (!lock || !visible_.load() || !session_.resting() ||
        !Application::GetInstance().IsLocalInteractionActive())
        return;
    session_.Restart(lv_tick_get());
    ResetBlocks();
    ShowRest(false);
    lv_obj_move_foreground(back_);
}

void BlockStackGame::Poll() {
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
    if (wobble_started_ != 0) {
        const int wave = BlockStackLogic::WobbleAt(now - wobble_started_, wobble_offset_);
        if (wave != wobble_offset_ || now - wobble_started_ >= 540) {
            wobble_offset_ = wave;
            if (wave == 0)
                wobble_started_ = 0;
            LayoutStack();
        }
    }
}

int BlockStackGame::BlockAt(lv_obj_t* target) const {
    for (int i = 0; i < kBlocks; ++i) {
        if (blocks_[i] == target)
            return i;
    }
    return -1;
}

void BlockStackGame::Event(lv_event_t* event) {
    auto* self = static_cast<BlockStackGame*>(lv_event_get_user_data(event));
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
    if (!self->visible_.load() || self->session_.resting())
        return;
    const int index = self->BlockAt(target);
    if (index < 0)
        return;
    auto input = lv_event_get_indev(event);
    lv_point_t point{};
    if (input)
        lv_indev_get_point(input, &point);
    if (code == LV_EVENT_PRESSED) {
        self->drag_ = index;
        self->drag_dx_ = point.x - lv_obj_get_x(target);
        self->drag_dy_ = point.y - lv_obj_get_y(target);
    } else if (code == LV_EVENT_PRESSING && self->drag_ == index) {
        lv_obj_set_pos(target, point.x - self->drag_dx_, point.y - self->drag_dy_);
    } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && self->drag_ == index) {
        self->drag_ = -1;
        const int cx = lv_obj_get_x(target) + self->sprites_[index].w / 2;
        const int cy = lv_obj_get_y(target) + self->sprites_[index].h / 2;
        const bool tap = std::abs(cx - (self->tray_x_[index] + self->sprites_[index].w / 2)) < 10 &&
                         std::abs(cy - (self->tray_y_[index] + self->sprites_[index].h / 2)) < 10;
        if (tap || BlockStackLogic::NearTower(cx)) {
            const int offset = tap ? 0 : (cx - BlockStackLogic::kCenterX);
            Application::GetInstance().Schedule([self, index, offset]() {
                DisplayLockGuard lock(self->display_);
                if (lock && self->visible_.load() && !self->session_.resting())
                    self->PlaceBlock(index, offset);
            });
        } else {
            self->ReturnBlock(index);
        }
    }
}

void BlockStackGame::DebugEnter() { Enter(); }

void BlockStackGame::DebugPlace(int index, int offset) { PlaceBlock(index, offset); }

void BlockStackGame::DebugWobble(uint32_t elapsed_ms) {
    if (wobble_started_ == 0)
        wobble_started_ = lv_tick_get();
    wobble_offset_ =
        BlockStackLogic::WobbleAt(elapsed_ms, wobble_offset_ == 0 ? 10 : wobble_offset_);
    LayoutStack();
}
#endif

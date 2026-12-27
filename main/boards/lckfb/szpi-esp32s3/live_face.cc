#include "live_face.h"
#include "home_entry_layout.h"
#ifndef CONFIG_USE_EMOTE_MESSAGE_STYLE
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "application.h"
#include "gentle_alloc.h"
#include "live_face_sounds.h"

#ifndef LIVE_FACE_HOST
#include "device_state.h"
#endif

namespace {
constexpr int kRootW = 168;
constexpr int kRootH = 176;
constexpr int kHeadW = 148;
constexpr int kHeadH = 156;
constexpr uint32_t kFur = 0xF6D2B0;
constexpr uint32_t kFurShade = 0xE4B48C;
constexpr uint32_t kFurLight = 0xFFE6CC;
constexpr uint32_t kEarIn = 0xF3A8B6;
constexpr uint32_t kInk = 0x3A2A28;
constexpr uint32_t kBlush = 0xF0A0AE;
constexpr uint32_t kNose = 0xE08990;
constexpr uint32_t kTongue = 0xF08A9A;
constexpr uint32_t kPaw = 0xF3D7B8;
constexpr uint32_t kPawEdge = 0xD7B08A;
constexpr uint32_t kPad = 0xF0A0B0;
constexpr uint32_t kStar = 0xF6C84D;
constexpr uint32_t kHeart = 0xF07A96;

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

float Clamp01(float value) { return value < 0.f ? 0.f : (value > 1.f ? 1.f : value); }

float CoverEllipse(int x, int y, float cx, float cy, float rx, float ry) {
    const float nx = (x + 0.5f - cx) / rx;
    const float ny = (y + 0.5f - cy) / ry;
    const float d = std::sqrt(nx * nx + ny * ny);
    return Clamp01((1.f - d) * std::min(rx, ry) + 0.5f);
}

void AllocSprite(LiveFace* unused, uint8_t*& pixels, lv_image_dsc_t& image, int w, int h) {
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
}

void Stamp(uint8_t* pixels, int w, int h, int x, int y, uint32_t color, float cover) {
    if (!pixels || cover <= 0.f || x < 0 || y < 0 || x >= w || y >= h)
        return;
    auto* rgb = reinterpret_cast<uint16_t*>(pixels);
    auto* alpha = pixels + w * h * 2;
    const int i = y * w + x;
    const int add = Clamp8(int(cover * 255.f + 0.5f));
    if (add <= 0)
        return;
    if (alpha[i] == 0) {
        rgb[i] = Rgb565(color);
        alpha[i] = uint8_t(add);
        return;
    }
    const uint16_t prev = rgb[i];
    const uint32_t pr = ((prev >> 11) & 31) * 255 / 31;
    const uint32_t pg = ((prev >> 5) & 63) * 255 / 63;
    const uint32_t pb = (prev & 31) * 255 / 31;
    const uint32_t mixed = Mix((pr << 16) | (pg << 8) | pb, color, add);
    rgb[i] = Rgb565(mixed);
    alpha[i] = uint8_t(std::max(int(alpha[i]), add));
}

void FillEllipse(uint8_t* pixels, int w, int h, float cx, float cy, float rx, float ry,
                 uint32_t color) {
    const int x0 = std::max(0, int(cx - rx - 1));
    const int y0 = std::max(0, int(cy - ry - 1));
    const int x1 = std::min(w - 1, int(cx + rx + 1));
    const int y1 = std::min(h - 1, int(cy + ry + 1));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x)
            Stamp(pixels, w, h, x, y, color, CoverEllipse(x, y, cx, cy, rx, ry));
    }
}

void StrokeCurve(uint8_t* pixels, int w, int h, float x0, float y0, float x1, float y1, float x2,
                 float y2, float thickness, uint32_t color) {
    for (int i = 0; i <= 28; ++i) {
        const float t = i / 28.f;
        const float u = 1.f - t;
        const float x = u * u * x0 + 2.f * u * t * x1 + t * t * x2;
        const float y = u * u * y0 + 2.f * u * t * y1 + t * t * y2;
        FillEllipse(pixels, w, h, x, y, thickness, thickness, color);
    }
}

lv_obj_t* MakeImage(lv_obj_t* parent) {
    auto* obj = lv_image_create(parent);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

int ToyY(Display* display) { return display ? display->GetTopBarBottom() + 6 : 30; }
}  // namespace

LiveFace::LiveFace(Display* display, AccelSource* accel, std::function<bool()> home_busy)
    : display_(display), accel_(accel), home_busy_(std::move(home_busy)) {}

void LiveFace::BuildSprites() {
    auto prep = [](Sprite& sprite, int w, int h) {
        sprite.w = w;
        sprite.h = h;
        AllocSprite(nullptr, sprite.pixels, sprite.image, w, h);
    };

    prep(head_sprite_, kHeadW, kHeadH);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 40, 34, 20, 22, kFurShade);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 108, 34, 20, 22, kFurShade);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 40, 36, 16, 18, kFur);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 108, 36, 16, 18, kFur);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 40, 38, 9, 11, kEarIn);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 108, 38, 9, 11, kEarIn);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 74, 90, 60, 58, kFurShade);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 74, 88, 56, 54, kFur);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 62, 74, 28, 22, kFurLight);

    prep(eye_idle_, 26, 28);
    FillEllipse(eye_idle_.pixels, 26, 28, 13, 15, 11, 12.5f, kInk);
    FillEllipse(eye_idle_.pixels, 26, 28, 9, 10, 3.4f, 3.6f, 0xFFFFFF);
    FillEllipse(eye_idle_.pixels, 26, 28, 17, 19, 1.6f, 1.7f, 0xFFF6EA);

    prep(eye_big_, 30, 32);
    FillEllipse(eye_big_.pixels, 30, 32, 15, 17, 13, 14.5f, kInk);
    FillEllipse(eye_big_.pixels, 30, 32, 10, 11, 4.2f, 4.4f, 0xFFFFFF);
    FillEllipse(eye_big_.pixels, 30, 32, 20, 22, 2.0f, 2.1f, 0xFFF6EA);
    FillEllipse(eye_big_.pixels, 30, 32, 21, 12, 1.5f, 1.5f, 0xFFFFFF);

    prep(eye_blink_, 26, 12);
    StrokeCurve(eye_blink_.pixels, 26, 12, 3, 7, 13, 3, 23, 7, 1.8f, kInk);

    for (int i = 0; i < 2; ++i) {
        prep(eye_happy_[i], 28, 16);
        if (i == 0)
            StrokeCurve(eye_happy_[i].pixels, 28, 16, 3, 12, 14, 3, 25, 12, 2.3f, kInk);
        else
            StrokeCurve(eye_happy_[i].pixels, 28, 16, 3, 12, 14, 3, 25, 12, 2.3f, kInk);
        prep(eye_sneeze_[i], 28, 18);
        if (i == 0) {
            StrokeCurve(eye_sneeze_[i].pixels, 28, 18, 6, 3, 14, 9, 22, 9, 2.2f, kInk);
            StrokeCurve(eye_sneeze_[i].pixels, 28, 18, 6, 15, 14, 9, 22, 9, 2.2f, kInk);
        } else {
            StrokeCurve(eye_sneeze_[i].pixels, 28, 18, 22, 3, 14, 9, 6, 9, 2.2f, kInk);
            StrokeCurve(eye_sneeze_[i].pixels, 28, 18, 22, 15, 14, 9, 6, 9, 2.2f, kInk);
        }
    }

    prep(eye_swirl_, 26, 26);
    for (int i = 0; i < 46; ++i) {
        const float t = i / 45.f;
        const float ang = t * 10.2f;
        const float rad = 2.2f + t * 8.4f;
        FillEllipse(eye_swirl_.pixels, 26, 26, 13 + std::cos(ang) * rad, 13 + std::sin(ang) * rad,
                    1.7f, 1.7f, kInk);
    }

    prep(blush_soft_, 22, 12);
    FillEllipse(blush_soft_.pixels, 22, 12, 11, 6, 10, 5, kBlush);
    prep(blush_bright_, 24, 14);
    FillEllipse(blush_bright_.pixels, 24, 14, 12, 7, 11, 6, 0xEE8A9C);

    prep(nose_sprite_, 12, 10);
    FillEllipse(nose_sprite_.pixels, 12, 10, 6, 5, 5, 4, kNose);
    FillEllipse(nose_sprite_.pixels, 12, 10, 4.5f, 3.8f, 1.5f, 1.3f, 0xF7C2C6);

    prep(mouth_smile_, 28, 14);
    StrokeCurve(mouth_smile_.pixels, 28, 14, 4, 4, 14, 12, 24, 4, 1.7f, kInk);
    prep(mouth_happy_, 32, 16);
    StrokeCurve(mouth_happy_.pixels, 32, 16, 3, 4, 16, 14, 29, 4, 2.0f, kInk);
    prep(mouth_open_, 30, 22);
    FillEllipse(mouth_open_.pixels, 30, 22, 15, 12, 12, 9, kInk);
    FillEllipse(mouth_open_.pixels, 30, 22, 15, 15, 7, 5, kTongue);
    prep(mouth_sneeze_, 16, 16);
    FillEllipse(mouth_sneeze_.pixels, 16, 16, 8, 8, 5.5f, 5.5f, kInk);
    FillEllipse(mouth_sneeze_.pixels, 16, 16, 8, 9, 3.0f, 2.6f, kTongue);
    prep(mouth_wavy_, 28, 12);
    StrokeCurve(mouth_wavy_.pixels, 28, 12, 3, 6, 9, 2, 15, 7, 1.6f, kInk);
    StrokeCurve(mouth_wavy_.pixels, 28, 12, 15, 7, 21, 11, 26, 5, 1.6f, kInk);
    prep(mouth_hide_, 24, 12);
    StrokeCurve(mouth_hide_.pixels, 24, 12, 4, 4, 12, 10, 20, 5, 1.6f, kInk);

    for (int i = 0; i < 2; ++i) {
        prep(paw_sprite_[i], 50, 58);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 38, 18, 17, kPawEdge);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 38, 16.5f, 15.5f, kPaw);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 13, 20, 7.2f, 8.4f, kPawEdge);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 15, 7.6f, 9.0f, kPawEdge);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 37, 20, 7.2f, 8.4f, kPawEdge);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 13, 20, 6.0f, 7.2f, kPaw);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 15, 6.4f, 7.8f, kPaw);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 37, 20, 6.0f, 7.2f, kPaw);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 38, 8.0f, 7.0f, kPad);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 13, 20, 2.8f, 3.2f, kPad);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 25, 15, 3.0f, 3.4f, kPad);
        FillEllipse(paw_sprite_[i].pixels, 50, 58, 37, 20, 2.8f, 3.2f, kPad);
    }

    prep(star_sprite_, 16, 16);
    FillEllipse(star_sprite_.pixels, 16, 16, 8, 8, 2.2f, 7.2f, kStar);
    FillEllipse(star_sprite_.pixels, 16, 16, 8, 8, 7.2f, 2.2f, kStar);
    FillEllipse(star_sprite_.pixels, 16, 16, 8, 8, 2.0f, 2.0f, 0xFFF4C4);

    prep(heart_sprite_, 16, 14);
    FillEllipse(heart_sprite_.pixels, 16, 14, 5.5f, 5.2f, 4.2f, 4.0f, kHeart);
    FillEllipse(heart_sprite_.pixels, 16, 14, 10.5f, 5.2f, 4.2f, 4.0f, kHeart);
    FillEllipse(heart_sprite_.pixels, 16, 14, 8, 8.5f, 5.4f, 4.6f, kHeart);

    prep(puff_sprite_, 18, 14);
    FillEllipse(puff_sprite_.pixels, 18, 14, 6, 8, 4.5f, 3.6f, 0xFFF8F0);
    FillEllipse(puff_sprite_.pixels, 18, 14, 12, 6, 4.0f, 3.4f, 0xFFF8F0);
    FillEllipse(puff_sprite_.pixels, 18, 14, 13, 10, 2.2f, 2.0f, kStar);
}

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

    BuildSprites();

    root_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(root_);
    lv_obj_set_size(root_, kRootW, kRootH);
    lv_obj_set_pos(root_, LiveFaceLogic::kHeadCx - kRootW / 2, LiveFaceLogic::kHeadCy - 96);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);

    head_ = MakeImage(root_);
    SetSprite(head_, head_sprite_);
    lv_obj_set_pos(head_, 10, 8);
    blush_[0] = MakeImage(root_);
    blush_[1] = MakeImage(root_);
    eye_[0] = MakeImage(root_);
    eye_[1] = MakeImage(root_);
    nose_ = MakeImage(root_);
    mouth_ = MakeImage(root_);
    for (int i = 0; i < 4; ++i)
        spark_[i] = MakeImage(root_);
    paw_[0] = MakeImage(root_);
    paw_[1] = MakeImage(root_);
    heart_ = MakeImage(root_);
    puff_ = MakeImage(root_);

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

void LiveFace::Show(lv_obj_t* obj, bool visible) {
    if (!obj)
        return;
    if (visible)
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void LiveFace::SetSprite(lv_obj_t* obj, const Sprite& sprite) {
    if (!obj || !sprite.pixels)
        return;
    if (lv_image_get_src(obj) == &sprite.image)
        return;
    lv_image_set_src(obj, &sprite.image);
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

    Place(root_, LiveFaceLogic::kHeadCx - kRootW / 2 + lean_x_,
          LiveFaceLogic::kHeadCy - 96 + lean_y_);

    const bool hide = mood_ == Mood::Hide;
    const bool dizzy = mood_ == Mood::Dizzy;
    const bool blink = mood_ == Mood::Blink;
    const bool pet = mood_ == Mood::Pet;
    const bool nose = mood_ == Mood::Nose;
    const bool tickle = mood_ == Mood::Tickle;
    const bool reveal = mood_ == Mood::Reveal;
    const bool happy = pet || tickle;

    SetSprite(blush_[0], happy || reveal ? blush_bright_ : blush_soft_);
    SetSprite(blush_[1], happy || reveal ? blush_bright_ : blush_soft_);
    Place(blush_[0], 34, 108);
    Place(blush_[1], 112, 108);
    Show(blush_[0], !hide);
    Show(blush_[1], !hide);

    SetSprite(nose_, nose_sprite_);
    Place(nose_, 78, 104);
    Show(nose_, true);

    for (int i = 0; i < 2; ++i) {
        if (hide) {
            Show(eye_[i], false);
        } else if (dizzy) {
            SetSprite(eye_[i], eye_swirl_);
            Place(eye_[i], i == 0 ? 50 : 92, 78);
            Show(eye_[i], true);
        } else if (blink) {
            SetSprite(eye_[i], eye_blink_);
            Place(eye_[i], i == 0 ? 50 : 92, 86);
            Show(eye_[i], true);
        } else if (happy) {
            SetSprite(eye_[i], eye_happy_[i]);
            Place(eye_[i], i == 0 ? 48 : 92, 82);
            Show(eye_[i], true);
        } else if (nose) {
            SetSprite(eye_[i], eye_sneeze_[i]);
            Place(eye_[i], i == 0 ? 48 : 92, 80);
            Show(eye_[i], true);
        } else if (reveal) {
            SetSprite(eye_[i], eye_big_);
            Place(eye_[i], (i == 0 ? 48 : 90) + look_x, 74 + look_y);
            Show(eye_[i], true);
        } else {
            SetSprite(eye_[i], eye_idle_);
            Place(eye_[i], (i == 0 ? 50 : 92) + look_x, 78 + look_y);
            Show(eye_[i], true);
        }

        SetSprite(paw_[i], paw_sprite_[i]);
        Place(paw_[i], i == 0 ? 34 : 84, 58);
        Show(paw_[i], hide);
    }

    if (hide) {
        SetSprite(mouth_, mouth_hide_);
        Place(mouth_, 72, 126);
    } else if (reveal) {
        SetSprite(mouth_, mouth_open_);
        Place(mouth_, 69, 116);
    } else if (happy) {
        SetSprite(mouth_, pet ? mouth_open_ : mouth_happy_);
        Place(mouth_, pet ? 69 : 68, pet ? 116 : 118);
    } else if (nose) {
        SetSprite(mouth_, mouth_sneeze_);
        Place(mouth_, 76, 116);
    } else if (dizzy) {
        SetSprite(mouth_, mouth_wavy_);
        Place(mouth_, 70, 120);
    } else {
        SetSprite(mouth_, mouth_smile_);
        Place(mouth_, 70, 118);
    }
    Show(mouth_, true);

    const int star_x[4] = {18, 134, 24, 128};
    const int star_y[4] = {46, 42, 128, 130};
    for (int i = 0; i < 4; ++i) {
        SetSprite(spark_[i], star_sprite_);
        Place(spark_[i], star_x[i], star_y[i]);
        Show(spark_[i], tickle || reveal || dizzy);
    }

    SetSprite(heart_, heart_sprite_);
    Place(heart_, 128, 28);
    Show(heart_, pet);

    SetSprite(puff_, puff_sprite_);
    Place(puff_, 100, 112);
    Show(puff_, nose);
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

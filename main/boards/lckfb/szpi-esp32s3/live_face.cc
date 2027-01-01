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
#else
enum {
    kDeviceStateIdle = 3,
    kDeviceStateListening = 5,
    kDeviceStateSpeaking = 6,
    kDeviceStateNotifying = 7
};
#endif

namespace {
constexpr int kRootW = 168;
constexpr int kRootH = 168;
constexpr int kHeadW = 136;
constexpr int kHeadH = 136;
constexpr uint32_t kYellow = 0xFFCC4D;
constexpr uint32_t kYellowHi = 0xFFD452;
constexpr uint32_t kRim = 0xE5A428;
constexpr uint32_t kInk = 0x4A2E1B;
constexpr uint32_t kBlush = 0xFF8A9A;
constexpr uint32_t kTongue = 0xFF8A9A;
constexpr uint32_t kHand = 0xFFCC4D;
constexpr uint32_t kHandEdge = 0xD49020;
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
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 68, 68, 64, 64, kRim);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 68, 68, 60, 60, kYellow);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 54, 50, 28, 22, kYellowHi);
    FillEllipse(head_sprite_.pixels, kHeadW, kHeadH, 48, 44, 14, 10, 0xFFE08A);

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
    FillEllipse(blush_bright_.pixels, 24, 14, 12, 7, 11, 6, kBlush);

    prep(nose_sprite_, 4, 4);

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
    prep(mouth_o_, 18, 18);
    FillEllipse(mouth_o_.pixels, 18, 18, 9, 9, 7.2f, 7.4f, kInk);
    FillEllipse(mouth_o_.pixels, 18, 18, 9, 9, 3.6f, 3.8f, 0x6A3A28);
    prep(mouth_pout_, 26, 14);
    StrokeCurve(mouth_pout_.pixels, 26, 14, 4, 10, 13, 3, 22, 10, 1.8f, kInk);
    prep(mouth_yawn_, 28, 26);
    FillEllipse(mouth_yawn_.pixels, 28, 26, 14, 14, 10, 11, kInk);
    FillEllipse(mouth_yawn_.pixels, 28, 26, 14, 17, 5.5f, 5.0f, kTongue);
    prep(mouth_kiss_, 34, 24);
    FillEllipse(mouth_kiss_.pixels, 34, 24, 17, 13, 12.0f, 9.0f, kInk);
    FillEllipse(mouth_kiss_.pixels, 34, 24, 12, 12, 6.4f, 6.0f, 0xFF8A9A);
    FillEllipse(mouth_kiss_.pixels, 34, 24, 22, 12, 6.4f, 6.0f, 0xFF8A9A);
    FillEllipse(mouth_kiss_.pixels, 34, 24, 17, 13, 3.4f, 3.0f, 0xC45A6A);
    prep(mouth_laugh_, 42, 30);
    FillEllipse(mouth_laugh_.pixels, 42, 30, 21, 16, 18.0f, 12.5f, kInk);
    FillEllipse(mouth_laugh_.pixels, 42, 30, 21, 20, 11.0f, 7.0f, kTongue);
    FillEllipse(mouth_laugh_.pixels, 42, 30, 21, 10, 12.0f, 4.0f, 0xFFF6EA);
    prep(mouth_shock_, 28, 30);
    FillEllipse(mouth_shock_.pixels, 28, 30, 14, 16, 11.0f, 13.0f, kInk);
    FillEllipse(mouth_shock_.pixels, 28, 30, 14, 17, 6.0f, 7.5f, 0x6A3A28);
    prep(mouth_hiccup_, 14, 12);
    FillEllipse(mouth_hiccup_.pixels, 14, 12, 7, 6, 4.2f, 3.4f, kInk);
    prep(mouth_talk_, 26, 16);
    FillEllipse(mouth_talk_.pixels, 26, 16, 13, 8, 9.0f, 6.2f, kInk);
    FillEllipse(mouth_talk_.pixels, 26, 16, 13, 10, 5.0f, 3.2f, kTongue);
    prep(eye_sleepy_, 26, 14);
    StrokeCurve(eye_sleepy_.pixels, 26, 14, 3, 6, 13, 10, 23, 6, 1.8f, kInk);
    prep(cheek_puff_, 36, 30);
    FillEllipse(cheek_puff_.pixels, 36, 30, 18, 16, 16.0f, 13.0f, kRim);
    FillEllipse(cheek_puff_.pixels, 36, 30, 18, 16, 14.2f, 11.4f, kYellow);
    FillEllipse(cheek_puff_.pixels, 36, 30, 14, 12, 6.0f, 4.4f, kYellowHi);
    prep(brow_sprite_, 18, 8);
    StrokeCurve(brow_sprite_.pixels, 18, 8, 2, 6, 9, 2, 16, 5, 1.5f, kInk);
    prep(brow_raise_, 20, 10);
    StrokeCurve(brow_raise_.pixels, 20, 10, 2, 8, 10, 2, 18, 7, 1.7f, kInk);
    prep(food_sprite_, 22, 20);
    FillEllipse(food_sprite_.pixels, 22, 20, 11, 12, 8.0f, 7.0f, 0xE85A4A);
    FillEllipse(food_sprite_.pixels, 22, 20, 8, 9, 2.4f, 2.0f, 0xFFD0C4);
    FillEllipse(food_sprite_.pixels, 22, 20, 14, 5, 3.2f, 2.2f, 0x5CBC6A);
    prep(note_sprite_, 16, 20);
    FillEllipse(note_sprite_.pixels, 16, 20, 5, 15, 4.0f, 3.2f, kInk);
    FillEllipse(note_sprite_.pixels, 16, 20, 9, 4, 1.4f, 6.5f, kInk);
    FillEllipse(note_sprite_.pixels, 16, 20, 12, 6, 3.2f, 1.6f, kInk);
    prep(kiss_heart_, 28, 24);
    FillEllipse(kiss_heart_.pixels, 28, 24, 9, 9, 7.0f, 6.6f, kHeart);
    FillEllipse(kiss_heart_.pixels, 28, 24, 19, 9, 7.0f, 6.6f, kHeart);
    FillEllipse(kiss_heart_.pixels, 28, 24, 14, 15, 9.0f, 7.4f, kHeart);

    for (int i = 0; i < 2; ++i) {
        prep(paw_sprite_[i], 52, 56);
        // Classic yellow emoji hands: rounded palm, three soft fingers, amber rim.
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 26, 34, 20, 18, kHandEdge);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 26, 34, 18, 16, kHand);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 14, 18, 7.4f, 10.5f, kHandEdge);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 26, 14, 7.6f, 11.0f, kHandEdge);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 38, 18, 7.4f, 10.5f, kHandEdge);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 14, 18, 5.8f, 9.0f, kHand);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 26, 14, 6.0f, 9.4f, kHand);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 38, 18, 5.8f, 9.0f, kHand);
        FillEllipse(paw_sprite_[i].pixels, 52, 56, 20, 30, 8, 6, kYellowHi);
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

    prep(reward_star_sprite_, 16, 16);
    FillEllipse(reward_star_sprite_.pixels, 16, 16, 8, 8, 2.2f, 7.2f, kStar);
    FillEllipse(reward_star_sprite_.pixels, 16, 16, 8, 8, 7.2f, 2.2f, kStar);
    FillEllipse(reward_star_sprite_.pixels, 16, 16, 8, 8, 2.0f, 2.0f, 0xFFF4C4);

    prep(rainbow_sprite_, 120, 36);
    const uint32_t bands[5] = {0xF05A5A, 0xF0A03A, 0xF6C84D, 0x5CBC6A, 0x4C8FE8};
    for (int i = 0; i < 5; ++i) {
        const float rx = 54.f - i * 5.f;
        const float ry = 28.f - i * 3.f;
        for (int y = 0; y < 36; ++y) {
            for (int x = 0; x < 120; ++x) {
                const float nx = (x + 0.5f - 60.f) / rx;
                const float ny = (y + 0.5f - 32.f) / ry;
                const float d = std::sqrt(nx * nx + ny * ny);
                if (y < 32 && d > 0.78f && d < 1.02f)
                    Stamp(rainbow_sprite_.pixels, 120, 36, x, y, bands[i], 1.f);
            }
        }
    }
}

void LiveFace::Initialize() {
    if (ready_ || !display_ || !display_->IsSetupUICalled())
        return;
    DisplayLockGuard lock(display_);
    if (!lock || !lv_layer_top())
        return;

    // Keep the touch catcher on the screen, behind lv_layer_top(). The 玩具
    // button lives on that top layer, so it always receives its own taps.
    hit_ = lv_obj_create(lv_screen_active());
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
    face_cy_ = LiveFaceLogic::FaceCenterY(display_->GetTopBarBottom());
    lv_obj_set_pos(root_, LiveFaceLogic::kHeadCx - kRootW / 2, face_cy_ - 84);
    lv_obj_set_style_bg_opa(root_, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_CLICKABLE);

    head_ = MakeImage(root_);
    SetSprite(head_, head_sprite_);
    lv_obj_set_pos(head_, 16, 16);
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
    rainbow_ = MakeImage(root_);
    action_hand_[0] = MakeImage(root_);
    action_hand_[1] = MakeImage(root_);
    cheek_[0] = MakeImage(root_);
    cheek_[1] = MakeImage(root_);
    brow_[0] = MakeImage(root_);
    brow_[1] = MakeImage(root_);
    food_ = MakeImage(root_);
    note_[0] = MakeImage(root_);
    note_[1] = MakeImage(root_);
    for (int i = 0; i < 5; ++i)
        reward_star_[i] = MakeImage(root_);

    ready_ = true;
    last_ms_ = lv_tick_get();
    next_blink_ms_ = last_ms_ + 2800;
    next_surprise_ms_ = last_ms_ + 42000;
    SetHomeVisible(true);
    RaiseToyButton();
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
    if (preview_covering_)
        return true;
    if (home_busy_ && home_busy_())
        return true;
    return Application::GetInstance().IsLocalInteractionActive();
}

void LiveFace::HideStockFace() {
    if (display_)
        display_->SetStockFaceHidden(shown_);
}

void LiveFace::RaiseToyButton() {
    auto* layer = lv_layer_top();
    if (!layer)
        return;
    lv_obj_update_layout(layer);
    const uint32_t children = lv_obj_get_child_cnt(layer);
    for (uint32_t i = 0; i < children; ++i) {
        auto* child = lv_obj_get_child(layer, i);
        if (!child || child == root_)
            continue;
        if (lv_obj_get_x(child) == kHomeToyX && lv_obj_get_width(child) == kHomeToyW &&
            lv_obj_get_height(child) == kHomeToyH) {
            lv_obj_move_foreground(child);
            return;
        }
    }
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
        RaiseToyButton();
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
        look_y == drawn_look_y_ && lean_x_ == drawn_lean_x_ && lean_y_ == drawn_lean_y_ &&
        listen_dx_ == drawn_listen_dx_ && listen_dy_ == drawn_listen_dy_ &&
        talk_open_ == drawn_talk_open_)
        return;
    paint_dirty_ = false;
    drawn_mood_ = mood_;
    drawn_look_x_ = look_x;
    drawn_look_y_ = look_y;
    drawn_lean_x_ = lean_x_;
    drawn_lean_y_ = lean_y_;
    drawn_listen_dx_ = listen_dx_;
    drawn_listen_dy_ = listen_dy_;
    drawn_talk_open_ = talk_open_;

    Place(root_, LiveFaceLogic::kHeadCx - kRootW / 2 + lean_x_ + action_dx_ + listen_dx_,
          face_cy_ - 84 + lean_y_ + action_dy_ + listen_dy_);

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
    Place(blush_[0], 36, 100);
    Place(blush_[1], 108, 100);
    Show(blush_[0], !hide);
    Show(blush_[1], !hide);

    Show(nose_, false);

    for (int i = 0; i < 2; ++i) {
        if (hide) {
            Show(eye_[i], false);
        } else if (dizzy) {
            SetSprite(eye_[i], eye_swirl_);
            Place(eye_[i], i == 0 ? 50 : 92, 70);
            Show(eye_[i], true);
        } else if (blink) {
            SetSprite(eye_[i], eye_blink_);
            Place(eye_[i], i == 0 ? 50 : 92, 78);
            Show(eye_[i], true);
        } else if (happy) {
            SetSprite(eye_[i], eye_happy_[i]);
            Place(eye_[i], i == 0 ? 48 : 92, 74);
            Show(eye_[i], true);
        } else if (nose) {
            SetSprite(eye_[i], eye_sneeze_[i]);
            Place(eye_[i], i == 0 ? 48 : 92, 72);
            Show(eye_[i], true);
        } else if (reveal) {
            SetSprite(eye_[i], eye_big_);
            Place(eye_[i], (i == 0 ? 48 : 90) + look_x, 66 + look_y);
            Show(eye_[i], true);
        } else {
            SetSprite(eye_[i], eye_idle_);
            Place(eye_[i], (i == 0 ? 50 : 92) + look_x, 70 + look_y);
            Show(eye_[i], true);
        }

        SetSprite(paw_[i], paw_sprite_[i]);
        Place(paw_[i], i == 0 ? 34 : 82, 52);
        Show(paw_[i], hide);
    }

    if (hide) {
        SetSprite(mouth_, mouth_hide_);
        Place(mouth_, 72, 116);
    } else if (reveal) {
        SetSprite(mouth_, mouth_open_);
        Place(mouth_, 69, 108);
    } else if (happy) {
        SetSprite(mouth_, pet ? mouth_open_ : mouth_happy_);
        Place(mouth_, pet ? 69 : 68, pet ? 108 : 110);
    } else if (nose) {
        SetSprite(mouth_, mouth_sneeze_);
        Place(mouth_, 76, 108);
    } else if (dizzy) {
        SetSprite(mouth_, mouth_wavy_);
        Place(mouth_, 70, 112);
    } else {
        SetSprite(mouth_, mouth_smile_);
        Place(mouth_, 70, 110);
    }
    Show(mouth_, true);

    const int star_x[4] = {20, 132, 24, 128};
    const int star_y[4] = {36, 32, 120, 122};
    for (int i = 0; i < 4; ++i) {
        SetSprite(spark_[i], star_sprite_);
        Place(spark_[i], star_x[i], star_y[i]);
        Show(spark_[i], tickle || reveal || dizzy);
    }

    SetSprite(heart_, heart_sprite_);
    Place(heart_, 132, 22);
    Show(heart_, pet);

    SetSprite(puff_, puff_sprite_);
    Place(puff_, 98, 104);
    Show(puff_, nose);

    const bool acting = action_ != LiveFaceLogic::Action::None;
    const bool clap = action_ == LiveFaceLogic::Action::Clap;
    const bool hands_up = action_ == LiveFaceLogic::Action::HandsUp;
    const bool wave =
        action_ == LiveFaceLogic::Action::WaveHello || action_ == LiveFaceLogic::Action::WaveBye;
    const bool shy = action_ == LiveFaceLogic::Action::Shy;
    const bool eat = action_ == LiveFaceLogic::Action::Eat;
    const uint32_t elapsed = acting ? (lv_tick_get() - action_started_) : 0;
    for (int i = 0; i < 2; ++i) {
        SetSprite(action_hand_[i], paw_sprite_[i]);
        if (clap) {
            const int gap = ((action_started_ / 180) % 2 == 0) ? 0 : 8;
            Place(action_hand_[i], i == 0 ? 28 + gap : 88 - gap, 78);
        } else if (hands_up) {
            Place(action_hand_[i], i == 0 ? 22 : 94, 18);
        } else if (action_ == LiveFaceLogic::Action::WaveHello && i == 1) {
            const int wave_x = ((elapsed / 160) % 2 == 0) ? 104 : 116;
            Place(action_hand_[i], wave_x, 0);
        } else if (action_ == LiveFaceLogic::Action::WaveBye && i == 1) {
            const int wave_x = ((elapsed / 180) % 2 == 0) ? 98 : 116;
            Place(action_hand_[i], wave_x, 86);
        } else if (shy) {
            Place(action_hand_[i], i == 0 ? 28 : 88, 78);
        }
        Show(action_hand_[i], clap || hands_up || shy || (wave && i == 1));
        if (clap || hands_up || wave)
            Show(eye_[i], true);
        SetSprite(cheek_[i], cheek_puff_);
        Place(cheek_[i], i == 0 ? 6 : 126, 88);
        Show(cheek_[i], eat && !hide);
        const bool surprise = action_ == LiveFaceLogic::Action::Surprise;
        SetSprite(brow_[i], surprise ? brow_raise_ : brow_sprite_);
        Place(brow_[i], i == 0 ? 46 : 102, surprise ? 54 : 62);
        Show(brow_[i], (action_ == LiveFaceLogic::Action::Pout || surprise) && !hide);
    }
    if (acting && action_ == LiveFaceLogic::Action::Nod) {
        SetSprite(eye_[0], eye_happy_[0]);
        SetSprite(eye_[1], eye_happy_[1]);
        Place(eye_[0], 48, 74);
        Place(eye_[1], 92, 74);
    }
    if (acting && action_ == LiveFaceLogic::Action::Spin) {
        SetSprite(eye_[0], eye_big_);
        SetSprite(eye_[1], eye_big_);
    }
    if (acting && !hide) {
        if (action_ == LiveFaceLogic::Action::Laugh) {
            SetSprite(eye_[0], eye_happy_[0]);
            SetSprite(eye_[1], eye_happy_[1]);
            Place(eye_[0], 46, 70);
            Place(eye_[1], 94, 70);
        } else if (action_ == LiveFaceLogic::Action::WaveHello) {
            SetSprite(eye_[0], eye_idle_);
            SetSprite(eye_[1], eye_idle_);
            Place(eye_[0], 50, 68);
            Place(eye_[1], 92, 68);
        } else if (action_ == LiveFaceLogic::Action::WaveBye ||
                   action_ == LiveFaceLogic::Action::Dance) {
            SetSprite(eye_[0], eye_happy_[0]);
            SetSprite(eye_[1], eye_happy_[1]);
            Place(eye_[0], 48, 74);
            Place(eye_[1], 92, 74);
        } else if (action_ == LiveFaceLogic::Action::Surprise) {
            SetSprite(eye_[0], eye_big_);
            SetSprite(eye_[1], eye_big_);
            Place(eye_[0], 44, 62);
            Place(eye_[1], 92, 62);
        } else if (action_ == LiveFaceLogic::Action::Yawn ||
                   action_ == LiveFaceLogic::Action::Pout) {
            SetSprite(eye_[0], eye_sleepy_);
            SetSprite(eye_[1], eye_sleepy_);
            Place(eye_[0], 50, 76);
            Place(eye_[1], 92, 76);
        } else if (action_ == LiveFaceLogic::Action::Kiss) {
            SetSprite(eye_[0], eye_happy_[0]);
            SetSprite(eye_[1], eye_happy_[1]);
            Place(eye_[0], 48, 74);
            Place(eye_[1], 92, 74);
        } else if (shy) {
            SetSprite(eye_[0], eye_idle_);
            SetSprite(eye_[1], eye_idle_);
            Place(eye_[0], 46, 74);
            Place(eye_[1], 88, 74);
            Show(eye_[0], true);
            Show(eye_[1], true);
        } else if (action_ == LiveFaceLogic::Action::Hiccup) {
            SetSprite(eye_[0], eye_idle_);
            SetSprite(eye_[1], eye_blink_);
            Place(eye_[0], 50, 70);
            Place(eye_[1], 92, 78);
        }
        if (action_ == LiveFaceLogic::Action::Laugh) {
            SetSprite(mouth_, mouth_laugh_);
            Place(mouth_, 63, 100);
        } else if (action_ == LiveFaceLogic::Action::Surprise) {
            SetSprite(mouth_, mouth_shock_);
            Place(mouth_, 70, 102);
        } else if (action_ == LiveFaceLogic::Action::Hiccup) {
            SetSprite(mouth_, mouth_hiccup_);
            Place(mouth_, 78, 112);
        } else if (action_ == LiveFaceLogic::Action::Pout) {
            SetSprite(mouth_, mouth_pout_);
            Place(mouth_, 71, 114);
        } else if (action_ == LiveFaceLogic::Action::Yawn) {
            SetSprite(mouth_, mouth_yawn_);
            Place(mouth_, 70, 104);
        } else if (action_ == LiveFaceLogic::Action::Kiss) {
            SetSprite(mouth_, mouth_kiss_);
            Place(mouth_, 67, 104);
        } else if (eat) {
            SetSprite(mouth_, ((elapsed / 180) % 2 == 0) ? mouth_hiccup_ : mouth_smile_);
            Place(mouth_, 74, 112);
        } else if (action_ == LiveFaceLogic::Action::WaveHello) {
            SetSprite(mouth_, mouth_open_);
            Place(mouth_, 69, 108);
        } else if (wave || action_ == LiveFaceLogic::Action::Dance || shy) {
            SetSprite(mouth_, mouth_happy_);
            Place(mouth_, 68, 110);
        }
        if (shy || action_ == LiveFaceLogic::Action::Kiss) {
            SetSprite(blush_[0], blush_bright_);
            SetSprite(blush_[1], blush_bright_);
        }
        if (action_ == LiveFaceLogic::Action::Kiss) {
            SetSprite(heart_, kiss_heart_);
            Place(heart_, 128, 58 - int((elapsed / 180) % 3) * 6);
            Show(heart_, true);
        }
        if (action_ == LiveFaceLogic::Action::Hiccup) {
            SetSprite(puff_, puff_sprite_);
            Place(puff_, 96, 108);
            Show(puff_, true);
        }
    } else if (!hide && talk_open_ != 0 && mood_ == Mood::Idle) {
        SetSprite(mouth_, talk_open_ > 0 ? mouth_talk_ : mouth_smile_);
        Place(mouth_, talk_open_ > 0 ? 71 : 70, talk_open_ > 0 ? 108 : 110);
    }

    SetSprite(food_, food_sprite_);
    Place(food_, 44, 104);
    Show(food_, eat && !hide);
    for (int i = 0; i < 2; ++i) {
        SetSprite(note_[i], note_sprite_);
        const int bob = ((elapsed / 180) % 2 == 0) ? 0 : 6;
        Place(note_[i], i == 0 ? 18 : 132, (i == 0 ? 28 : 40) + bob);
        Show(note_[i], action_ == LiveFaceLogic::Action::Dance && !hide);
    }

    ApplyRewardSprites();
}

void LiveFace::ApplyRewardSprites() {
    SetSprite(rainbow_, rainbow_sprite_);
    Place(rainbow_, 24, 4);
    Show(rainbow_, stars_.rainbow());
    const int sx[5] = {28, 48, 76, 104, 124};
    const int sy[5] = {28, 14, 8, 14, 28};
    for (int i = 0; i < 5; ++i) {
        SetSprite(reward_star_[i], reward_star_sprite_);
        Place(reward_star_[i], sx[i], sy[i]);
        Show(reward_star_[i], i < stars_.count());
        if (reward_star_[i] && stars_.color() != 0)
            lv_obj_set_style_image_recolor(reward_star_[i], lv_color_hex(stars_.color()), 0);
        if (reward_star_[i])
            lv_obj_set_style_image_recolor_opa(
                reward_star_[i], stars_.color() == 0xF6C84D ? LV_OPA_TRANSP : LV_OPA_60, 0);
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
    if (phrase != LiveFaceLogic::PeekPhrase::None) {
        if (!keywords_.Accept(phrase, text, now))
            return;
        if (phrase == LiveFaceLogic::PeekPhrase::Hide)
            StartPeekHide(now);
        else if (phrase == LiveFaceLogic::PeekPhrase::Reveal)
            StartPeekReveal(now);
        return;
    }
    const auto action = LiveFaceLogic::MatchAction(text);
    if (action != LiveFaceLogic::Action::None) {
        if (last_action_ms_ != 0 && uint32_t(now - last_action_ms_) < 1600)
            return;
        StartAction(action, now);
        return;
    }
    if (LiveFaceLogic::WantsRainbow(text)) {
        stars_.ShowRainbow(now);
        paint_dirty_ = true;
        Paint();
        PlayCue(static_cast<int>(live_face_sounds::Cue::Rainbow));
        return;
    }
    // User speech that did not open a toy still lights a star. The board skips
    // this path after launching a toy, and assistant lines do not award stars.
    if (role_is_user_) {
        stars_.Light(now, LiveFaceLogic::MatchStarColor(text));
        paint_dirty_ = true;
        Paint();
        PlayCue(static_cast<int>(stars_.rainbow() ? live_face_sounds::Cue::Rainbow
                                                  : live_face_sounds::Cue::Star));
    }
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
        action_ == LiveFaceLogic::Action::None && now >= next_blink_ms_) {
        StartMood(Mood::Blink, now, LiveFaceLogic::kBlinkHoldMs);
        next_blink_ms_ = now + 3200;
    }
    if (peek_.state() == LiveFaceLogic::PeekState::Idle && mood_ == Mood::Idle &&
        action_ == LiveFaceLogic::Action::None && now >= next_surprise_ms_) {
        if (((now / 1000) % 2) == 0) {
            StartMood(Mood::Nose, now, 700);
        } else {
            StartAction(LiveFaceLogic::Action::Hiccup, now);
        }
        next_surprise_ms_ = now + 48000;
    }

    int talk = 0;
    int listen = 0;
    int listen_y = 0;
#ifdef LIVE_FACE_HOST
    const bool speaking = debug_speaking_;
    const bool listening = debug_listening_;
#else
    const int state = Application::GetInstance().GetDeviceState();
    const bool speaking = state == kDeviceStateSpeaking;
    const bool listening = state == kDeviceStateListening;
#endif
    if (speaking && action_ == LiveFaceLogic::Action::None && mood_ == Mood::Idle)
        talk = ((now / 160) % 2 == 0) ? 1 : -1;
    if (listening && action_ == LiveFaceLogic::Action::None) {
        listen = 16;
        listen_y = 8;
    }
    if (talk != talk_open_ || listen != listen_dx_ || listen_y != listen_dy_) {
        talk_open_ = talk;
        listen_dx_ = listen;
        listen_dy_ = listen_y;
        paint_dirty_ = true;
    }

    StepAction(now);
    if (stars_.Tick(now))
        paint_dirty_ = true;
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
    Application::GetInstance().Schedule(
        [this, message = std::string(text), user = role && std::strcmp(role, "user") == 0]() {
            DisplayLockGuard lock(display_);
            if (!lock)
                return;
            role_is_user_ = user;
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

void LiveFace::StartAction(LiveFaceLogic::Action action, uint32_t now) {
    if (action == LiveFaceLogic::Action::None || !shown_ || HomeBusy())
        return;
    if (peek_.state() != LiveFaceLogic::PeekState::Idle)
        return;
    action_ = action;
    action_started_ = now;
    last_action_ms_ = now;
    action_dx_ = 0;
    action_dy_ = 0;
    paint_dirty_ = true;
    Paint();
    using Cue = live_face_sounds::Cue;
    Cue cue = Cue::Nod;
    if (action == LiveFaceLogic::Action::Clap)
        cue = Cue::Clap;
    else if (action == LiveFaceLogic::Action::HandsUp)
        cue = Cue::HandsUp;
    else if (action == LiveFaceLogic::Action::Nod)
        cue = Cue::Nod;
    else if (action == LiveFaceLogic::Action::Spin)
        cue = Cue::Spin;
    else if (action == LiveFaceLogic::Action::WaveHello || action == LiveFaceLogic::Action::WaveBye)
        cue = Cue::Wave;
    else if (action == LiveFaceLogic::Action::Kiss)
        cue = Cue::Kiss;
    else if (action == LiveFaceLogic::Action::Yawn)
        cue = Cue::Yawn;
    else if (action == LiveFaceLogic::Action::Dance)
        cue = Cue::Dance;
    else if (action == LiveFaceLogic::Action::Hiccup)
        cue = Cue::Hiccup;
    else if (action == LiveFaceLogic::Action::Laugh)
        cue = Cue::Laugh;
    else
        cue = Cue::Giggle;
    PlayCue(static_cast<int>(cue));
}

void LiveFace::StepAction(uint32_t now) {
    if (action_ == LiveFaceLogic::Action::None)
        return;
    const uint32_t elapsed = now - action_started_;
    if (elapsed >= LiveFaceLogic::ActionHoldMs(action_)) {
        action_ = LiveFaceLogic::Action::None;
        action_dx_ = 0;
        action_dy_ = 0;
        paint_dirty_ = true;
        return;
    }
    int dx = 0;
    int dy = 0;
    if (action_ == LiveFaceLogic::Action::HandsUp) {
        dy = (elapsed / 180) % 2 == 0 ? -8 : -2;
    } else if (action_ == LiveFaceLogic::Action::Nod) {
        dy = (elapsed / 220) % 2 == 0 ? 0 : 5;
    } else if (action_ == LiveFaceLogic::Action::Spin) {
        const int step = int((elapsed / 120) % 8);
        constexpr int kDx[8] = {0, 6, 8, 6, 0, -6, -8, -6};
        constexpr int kDy[8] = {-8, -6, 0, 6, 8, 6, 0, -6};
        dx = kDx[step];
        dy = kDy[step];
    } else if (action_ == LiveFaceLogic::Action::Dance) {
        dx = (elapsed / 220) % 2 == 0 ? -14 : 14;
        dy = (elapsed / 220) % 2 == 0 ? 2 : -4;
    } else if (action_ == LiveFaceLogic::Action::Laugh) {
        dy = (elapsed / 160) % 2 == 0 ? -6 : 2;
    } else if (action_ == LiveFaceLogic::Action::Hiccup) {
        dy = (elapsed / 140) % 2 == 0 ? -4 : 0;
    } else if (action_ == LiveFaceLogic::Action::Yawn) {
        dy = 2;
    }
    const bool lively =
        action_ == LiveFaceLogic::Action::Clap || action_ == LiveFaceLogic::Action::WaveHello ||
        action_ == LiveFaceLogic::Action::WaveBye || action_ == LiveFaceLogic::Action::Eat ||
        action_ == LiveFaceLogic::Action::Kiss;
    if (dx != action_dx_ || dy != action_dy_ || lively) {
        action_dx_ = dx;
        action_dy_ = dy;
        paint_dirty_ = true;
    }
    action_started_ = now - elapsed;
}

void LiveFace::RequestAction(LiveFaceLogic::Action action) {
    Application::GetInstance().Schedule([this, action]() {
        DisplayLockGuard lock(display_);
        if (!lock)
            return;
        StartAction(action, lv_tick_get());
    });
}

void LiveFace::RequestStar(uint32_t color) {
    Application::GetInstance().Schedule([this, color]() {
        DisplayLockGuard lock(display_);
        if (!lock || !shown_ || HomeBusy())
            return;
        stars_.Light(lv_tick_get(), color);
        paint_dirty_ = true;
        Paint();
        PlayCue(static_cast<int>(stars_.rainbow() ? live_face_sounds::Cue::Rainbow
                                                  : live_face_sounds::Cue::Star));
    });
}

void LiveFace::RequestRainbow() {
    Application::GetInstance().Schedule([this]() {
        DisplayLockGuard lock(display_);
        if (!lock || !shown_ || HomeBusy())
            return;
        stars_.ShowRainbow(lv_tick_get());
        paint_dirty_ = true;
        Paint();
        PlayCue(static_cast<int>(live_face_sounds::Cue::Rainbow));
    });
}

void LiveFace::SetPreviewCovering(bool covering) {
    Application::GetInstance().Schedule([this, covering]() {
        preview_covering_ = covering;
        DisplayLockGuard lock(display_);
        if (!lock)
            return;
        SetHomeVisible(!HomeBusy());
        if (shown_)
            RaiseToyButton();
    });
}

void LiveFace::DebugShowIdle() {
    peek_.Reset();
    stars_.Reset();
    action_ = LiveFaceLogic::Action::None;
    action_dx_ = action_dy_ = 0;
    listen_dx_ = 0;
    listen_dy_ = 0;
    talk_open_ = 0;
    debug_speaking_ = false;
    debug_listening_ = false;
    mood_ = Mood::Idle;
    look_x_ = look_y_ = lean_x_ = lean_y_ = 0;
    paint_dirty_ = true;
    Paint();
}

void LiveFace::DebugTalk(bool speaking, bool listening) {
    DebugShowIdle();
    debug_speaking_ = speaking;
    debug_listening_ = listening;
    Tick(lv_tick_get());
}

void LiveFace::DebugActionFrame(LiveFaceLogic::Action action, uint32_t elapsed_ms) {
    DebugShowIdle();
    action_ = action;
    action_started_ = lv_tick_get() - elapsed_ms;
    StepAction(lv_tick_get());
    paint_dirty_ = true;
    Paint();
}

void LiveFace::DebugStarsRainbow() {
    DebugShowIdle();
    stars_.ShowRainbow(lv_tick_get());
    paint_dirty_ = true;
    Paint();
}
#endif

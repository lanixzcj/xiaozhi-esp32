#include <cassert>
#include <cstdio>
#include <string>

#include "application.h"
#include "home_entry_layout.h"
#include "live_face.h"
#include "live_face_logic.h"
#include "live_face_sounds.h"
#include "shake_detector.h"

static const char* output_dir = ".";

void Snapshot(const char* name) {
    lv_obj_update_layout(lv_screen_active());
    lv_obj_update_layout(lv_layer_top());
    auto image = lv_snapshot_take(lv_layer_top(), LV_COLOR_FORMAT_RGB888);
    assert(image);
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.ppm", output_dir, name);
    FILE* file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%u %u\n255\n", image->header.w, image->header.h);
    for (unsigned y = 0; y < image->header.h; y++) {
        auto row = image->data + y * image->header.stride;
        for (unsigned x = 0; x < image->header.w; x++) {
            fputc(row[x * 3 + 2], file);
            fputc(row[x * 3 + 1], file);
            fputc(row[x * 3], file);
        }
    }
    fclose(file);
    lv_draw_buf_destroy(image);
}

void Advance(unsigned ms) {
    lv_tick_inc(ms);
    lv_timer_handler();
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

int main(int argc, char** argv) {
    if (argc > 1)
        output_dir = argv[1];

    assert(LiveFaceLogic::MatchPeekPhrase("我们来玩藏猫猫") == LiveFaceLogic::PeekPhrase::Hide);
    assert(LiveFaceLogic::MatchPeekPhrase("躲猫猫") == LiveFaceLogic::PeekPhrase::Hide);
    assert(LiveFaceLogic::MatchPeekPhrase("你在哪里") == LiveFaceLogic::PeekPhrase::Reveal);
    assert(LiveFaceLogic::MatchPeekPhrase("你好呀") == LiveFaceLogic::PeekPhrase::None);
    assert(LiveFaceLogic::HitZone(50, 50, 24, 30) == LiveFaceLogic::Zone::Ignore);
    assert(LiveFaceLogic::HitZone(172, 70, 24, 30) == LiveFaceLogic::Zone::Head);
    assert(LiveFaceLogic::HitZone(172, 118, 24, 30) == LiveFaceLogic::Zone::Nose);
    assert(LiveFaceLogic::HitZone(120, 120, 24, 30) == LiveFaceLogic::Zone::Cheek);
    assert(LiveFaceLogic::LeanPixels(40) == 0);
    assert(LiveFaceLogic::LeanPixels(400) == 5);
    assert(LiveFaceLogic::LeanPixels(-900) == -6);

    LiveFaceLogic::Peekaboo peek;
    assert(peek.StartHide(1000));
    assert(!peek.StartHide(1100));
    assert(!peek.Tick(1000 + LiveFaceLogic::kPeekHideMs - 1));
    peek.Tick(1000 + LiveFaceLogic::kPeekHideMs);
    assert(peek.state() == LiveFaceLogic::PeekState::Revealing);
    assert(peek.Tick(1000 + LiveFaceLogic::kPeekHideMs + LiveFaceLogic::kPeekRevealMs));

    ShakeDetector shake;
    uint32_t t = 0;
    assert(!shake.Feed(0, 0, 8192, t));
    bool fired = false;
    for (int i = 0; i < 8; ++i) {
        t += 50;
        const int16_t jerk = (i % 2 == 0) ? 7000 : -7000;
        fired = shake.Feed(jerk, 0, 8192, t) || fired;
    }
    assert(fired);

    lv_init();
    auto driver = lv_display_create(320, 240);
    static uint32_t pixels[320 * 240];
    lv_display_set_buffers(driver, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(driver, [](lv_display_t* display, const lv_area_t*, uint8_t*) {
        lv_display_flush_ready(display);
    });

    auto* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0xFFF8EA), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    Box(lv_layer_top(), 0, 0, 320, 240, 0xFFF8EA);
    Box(lv_layer_top(), 0, 0, 320, 24, 0xEFE4CC);
    auto* toy = Box(lv_layer_top(), kHomeToyX, 30, kHomeToyW, kHomeToyH, 0xE2DFC4);
    lv_obj_set_style_radius(toy, 14, 0);
    lv_obj_add_flag(toy, LV_OBJ_FLAG_CLICKABLE);
    auto* toy_label = lv_label_create(toy);
    lv_label_set_text(toy_label, "TOY");
    lv_obj_center(toy_label);
    lv_obj_remove_flag(toy_label, LV_OBJ_FLAG_CLICKABLE);
    auto* subtitle = Box(lv_layer_top(), 16, 206, 288, 26, 0xF3E6C8);
    auto* subtitle_label = lv_label_create(subtitle);
    lv_label_set_text(subtitle_label, "hello");
    lv_obj_center(subtitle_label);

    Display display;
    LiveFace face(&display, nullptr, []() { return false; });
    face.Initialize();
    Advance(20);
    face.DebugShowIdle();

    lv_obj_update_layout(lv_screen_active());
    lv_obj_update_layout(lv_layer_top());
    lv_point_t toy_point{kHomeToyX + kHomeToyW / 2, 30 + kHomeToyH / 2};
    lv_obj_t* toy_hit = lv_indev_search_obj(lv_layer_top(), &toy_point);
    assert(toy_hit == toy);
    lv_point_t face_point{172, 112};
    assert(lv_indev_search_obj(lv_layer_top(), &face_point) != toy);
    lv_obj_t* face_hit = lv_indev_search_obj(lv_screen_active(), &face_point);
    assert(face_hit && face_hit != toy);
    lv_point_t empty_point{40, 160};
    lv_obj_t* empty_hit = lv_indev_search_obj(lv_screen_active(), &empty_point);
    assert(empty_hit && empty_hit != toy);

    assert(face.face_center_y() == LiveFaceLogic::FaceCenterY(24));
    Snapshot("face-idle");

    face.DebugActionFrame(LiveFaceLogic::Action::Clap, 200);
    Snapshot("face-action-clap");
    face.DebugActionFrame(LiveFaceLogic::Action::HandsUp, 200);
    Snapshot("face-action-hands-up");
    face.DebugStarsRainbow();
    Snapshot("face-stars-rainbow");
    face.DebugActionFrame(LiveFaceLogic::Action::WaveHello, 200);
    Snapshot("face-action-wave");
    face.DebugActionFrame(LiveFaceLogic::Action::WaveBye, 360);
    Snapshot("face-action-bye");
    face.DebugActionFrame(LiveFaceLogic::Action::Laugh, 200);
    Snapshot("face-laugh");
    face.DebugActionFrame(LiveFaceLogic::Action::Surprise, 200);
    Snapshot("face-surprise");
    face.DebugActionFrame(LiveFaceLogic::Action::Pout, 200);
    Snapshot("face-pout");
    face.DebugActionFrame(LiveFaceLogic::Action::Yawn, 200);
    Snapshot("face-yawn");
    face.DebugActionFrame(LiveFaceLogic::Action::Kiss, 200);
    Snapshot("face-kiss");
    face.DebugActionFrame(LiveFaceLogic::Action::Shy, 200);
    Snapshot("face-shy");
    face.DebugActionFrame(LiveFaceLogic::Action::Eat, 200);
    Snapshot("face-eat");
    face.DebugActionFrame(LiveFaceLogic::Action::Dance, 240);
    Snapshot("face-dance");
    face.DebugActionFrame(LiveFaceLogic::Action::Hiccup, 160);
    Snapshot("face-hiccup");
    face.DebugTalk(true, false);
    Snapshot("face-speaking");
    face.DebugTalk(false, true);
    Snapshot("face-listening");
    face.DebugShowIdle();

    face.DebugTap(172, 70);
    Application::GetInstance().Flush();
    Snapshot("face-pet-head");

    face.DebugShowIdle();
    Advance(600);
    face.DebugTap(172, 118);
    Application::GetInstance().Flush();
    Snapshot("face-poke-nose");

    face.DebugShowIdle();
    face.DebugShake();
    Snapshot("face-dizzy");

    face.DebugShowIdle();
    face.OnSpokenText("user", "藏猫猫");
    Application::GetInstance().Flush();
    Snapshot("face-peekaboo-hide");

    Advance(600);
    face.DebugTap(172, 112);
    Application::GetInstance().Flush();
    Snapshot("face-peekaboo-reveal");

    face.DebugShowIdle();
    face.OnSpokenText("user", "躲猫猫");
    Application::GetInstance().Flush();
    assert(face.peek_state() == LiveFaceLogic::PeekState::Hiding);
    face.OnSpokenText("user", "在哪里");
    Application::GetInstance().Flush();
    assert(face.peek_state() == LiveFaceLogic::PeekState::Revealing);

    auto& app = Application::GetInstance();
    const int sounds_before = app.sounds;
    face.DebugShowIdle();
    app.audio.busy = false;
    Advance(600);
    face.DebugTap(172, 70);
    app.Flush();
    assert(app.sounds == sounds_before + 1);
    assert(app.last == live_face_sounds::Get(live_face_sounds::Cue::Giggle));

    std::puts("face_check ok");
    return 0;
}

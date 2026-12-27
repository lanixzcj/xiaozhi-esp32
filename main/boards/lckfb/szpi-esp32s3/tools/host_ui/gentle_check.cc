#include <cassert>
#include <cstdio>
#include <string>

#include "application.h"
#include "bubble_game.h"
#include "gentle_play_sounds.h"
#include "music_box_game.h"
#include "paint_game.h"
#include "tilt_ball_game.h"
#include "xylophone_game.h"

static const char* output_dir = ".";
static lv_point_t finger{160, 120};
static lv_indev_state_t finger_state = LV_INDEV_STATE_RELEASED;

void Snapshot(const char* name) {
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

void Click(lv_obj_t* object) { lv_obj_send_event(object, LV_EVENT_SHORT_CLICKED, nullptr); }

void Hold(lv_obj_t* object, unsigned duration) {
    lv_obj_send_event(object, LV_EVENT_PRESSED, nullptr);
    Advance(duration);
    lv_obj_send_event(object, LV_EVENT_RELEASED, nullptr);
}

void Pointer(lv_indev_t* input, int x, int y, bool down, unsigned ms) {
    finger = {x, y};
    finger_state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    Advance(ms);
}

int main(int argc, char** argv) {
    if (argc > 1)
        output_dir = argv[1];
    lv_init();
    auto driver = lv_display_create(320, 240);
    static uint32_t pixels[320 * 240];
    lv_display_set_buffers(driver, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(driver, [](lv_display_t* display, const lv_area_t*, uint8_t*) {
        lv_display_flush_ready(display);
    });
    Display display;
    BubbleGame bubbles(&display, nullptr);
    PaintGame paint(&display);
    MusicBoxGame music(&display);
    XylophoneGame xylo(&display);
    TiltBallGame ball(&display, nullptr);
    bubbles.Initialize();
    paint.Initialize();
    music.Initialize();
    xylo.Initialize();
    ball.Initialize();
    auto layer = lv_layer_top();
    auto bubble_entry = lv_obj_get_child(layer, 0);
    auto bubble_panel = lv_obj_get_child(layer, 1);
    auto paint_entry = lv_obj_get_child(layer, 2);
    auto paint_panel = lv_obj_get_child(layer, 3);
    auto music_entry = lv_obj_get_child(layer, 4);
    auto music_panel = lv_obj_get_child(layer, 5);
    auto xylo_entry = lv_obj_get_child(layer, 6);
    auto xylo_panel = lv_obj_get_child(layer, 7);
    auto ball_entry = lv_obj_get_child(layer, 8);
    auto ball_panel = lv_obj_get_child(layer, 9);
    auto& app = Application::GetInstance();
    auto input = lv_indev_create();
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, [](lv_indev_t*, lv_indev_data_t* data) {
        data->point = finger;
        data->state = finger_state;
    });

    app.active = true;
    Click(bubble_entry);
    assert(!bubbles.IsVisible());
    app.active = false;

    Click(bubble_entry);
    Advance(80);
    assert(bubbles.IsVisible() && app.active);
    Snapshot("bubbles");
    Snapshot("bubbles-idle");
    auto first_bubble = lv_obj_get_child(bubble_panel, 0);
    Click(first_bubble);
    Advance(20);
    Advance(20);
    Snapshot("bubbles-swell");
    Advance(20);
    Advance(20);
    Advance(20);
    Advance(20);
    Snapshot("bubbles-burst");
    assert(lv_obj_has_flag(first_bubble, LV_OBJ_FLAG_HIDDEN));
    for (unsigned t = 0; t < 100; t += 20)
        Advance(20);
    Snapshot("bubbles-droplets");
    for (unsigned t = 0; t < 100; t += 20)
        Advance(20);
    Snapshot("bubbles-fade");
    for (unsigned t = 0; t < 360; t += 20)
        Advance(20);
    Snapshot("bubbles-respawn");
    assert(!lv_obj_has_flag(first_bubble, LV_OBJ_FLAG_HIDDEN));
    assert(app.sounds >= 1);
    assert(app.last == gentle_play_sounds::Get(gentle_play_sounds::Cue::Pop));
    app.audio.busy = false;
    Click(lv_obj_get_child(bubble_panel, lv_obj_get_child_count(bubble_panel) - 1));
    Advance(40);
    assert(!bubbles.IsVisible() && !app.active);

    Click(paint_entry);
    Advance(40);
    assert(paint.IsVisible() && app.active);
    auto canvas = lv_obj_get_child(paint_panel, 0);
    auto clear = lv_obj_get_child(paint_panel, 6);
    Pointer(input, 80, 100, true, 20);
    Pointer(input, 140, 130, true, 20);
    Pointer(input, 140, 130, false, 20);
    assert(paint.HasInk());
    Snapshot("paint");
    Hold(clear, 200);
    Advance(40);
    assert(paint.HasInk());
    Hold(clear, 1600);
    Advance(40);
    assert(!paint.HasInk());
    Click(lv_obj_get_child(paint_panel, lv_obj_get_child_count(paint_panel) - 1));
    Advance(40);
    assert(!paint.IsVisible() && !app.active);
    (void)canvas;

    Click(music_entry);
    Advance(40);
    assert(music.IsVisible());
    Click(lv_obj_get_child(music_panel, 0));
    Advance(80);
    assert(music.playing() == 0);
    assert(app.last == gentle_play_sounds::Get(gentle_play_sounds::Cue::Star));
    Snapshot("music");
    app.audio.busy = false;
    Click(lv_obj_get_child(music_panel, 1));
    Advance(80);
    assert(music.playing() == 1);
    assert(app.last == gentle_play_sounds::Get(gentle_play_sounds::Cue::Tiger));
    Click(lv_obj_get_child(music_panel, 6));
    Advance(40);
    assert(!music.IsVisible());

    Click(xylo_entry);
    Advance(40);
    assert(xylo.IsVisible());
    Click(lv_obj_get_child(xylo_panel, 0));
    Advance(40);
    assert(app.last == gentle_play_sounds::Get(gentle_play_sounds::Cue::C5));
    Click(lv_obj_get_child(xylo_panel, 5));
    Advance(40);
    assert(app.last == gentle_play_sounds::Get(gentle_play_sounds::Cue::C6));
    Snapshot("xylophone");
    Click(lv_obj_get_child(xylo_panel, 8));
    Advance(40);
    assert(!xylo.IsVisible());

    Click(ball_entry);
    Advance(40);
    assert(ball.IsVisible());
    const int before_x = ball.ball_x();
    const int before_y = ball.ball_y();
    Click(ball_panel);
    Advance(200);
    assert(ball.ball_x() != before_x || ball.ball_y() != before_y);
    Snapshot("ball");
    Click(lv_obj_get_child(ball_panel, 5));
    Advance(40);
    assert(!ball.IsVisible() && !app.active);

    Click(bubble_entry);
    Advance(40);
    Advance(180000);
    auto rest = lv_obj_get_child(bubble_panel, 13);
    assert(!lv_obj_has_flag(rest, LV_OBJ_FLAG_HIDDEN));
    auto restart = lv_obj_get_child(rest, 2);
    Hold(restart, 200);
    Advance(40);
    assert(!lv_obj_has_flag(rest, LV_OBJ_FLAG_HIDDEN));
    Hold(restart, 1600);
    Advance(40);
    assert(lv_obj_has_flag(rest, LV_OBJ_FLAG_HIDDEN));
    bubbles.RequestExit();
    Advance(40);

    lv_mem_monitor_t before{}, after{};
    lv_mem_monitor(&before);
    for (int i = 0; i < 8; ++i) {
        Click(bubble_entry);
        bubbles.RequestExit();
        Click(paint_entry);
        paint.RequestExit();
        Click(music_entry);
        music.RequestExit();
        Click(xylo_entry);
        xylo.RequestExit();
        Click(ball_entry);
        ball.RequestExit();
        Advance(40);
    }
    lv_mem_monitor(&after);
    assert(after.free_size >= before.free_size);
    assert(lv_mem_test() == LV_RESULT_OK);
    lv_indev_delete(input);
    puts(
        "gentle play: bubbles, paint, music box, xylophone, tilt ball, rest and heap checks "
        "passed");
}

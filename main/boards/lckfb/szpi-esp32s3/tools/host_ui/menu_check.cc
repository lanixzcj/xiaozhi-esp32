#include <cassert>
#include <cstdio>
#include <string>

#include "animal_touch_game.h"
#include "block_stack_game.h"
#include "bubble_game.h"
#include "clock_tool.h"
#include "dot_tap_game.h"
#include "music_box_game.h"
#include "paint_game.h"
#include "photo_puzzle_game.h"
#include "tilt_ball_game.h"
#include "toy_shelf.h"
#include "transport_touch_game.h"
#include "xylophone_game.h"

static lv_point_t finger{264, 172};
static lv_indev_state_t finger_state = LV_INDEV_STATE_RELEASED;

void Snapshot(const char* path) {
    lv_obj_update_layout(lv_layer_top());
    auto image = lv_snapshot_take(lv_layer_top(), LV_COLOR_FORMAT_RGB888);
    assert(image);
    FILE* file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%u %u\n255\n", image->header.w, image->header.h);
    for (unsigned y = 0; y < image->header.h; ++y) {
        const auto row = image->data + y * image->header.stride;
        for (unsigned x = 0; x < image->header.w; ++x) {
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

int main(int argc, char** argv) {
    lv_init();
    auto driver = lv_display_create(320, 240);
    static uint32_t pixels[320 * 240];
    lv_display_set_buffers(driver, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(driver, [](lv_display_t* display, const lv_area_t*, uint8_t*) {
        lv_display_flush_ready(display);
    });
    Display display;
    AnimalTouchGame animal(&display);
    TransportTouchGame transport(&display);
    DotTapGame dots(&display, nullptr);
    PhotoPuzzleGame puzzle(&display);
    ClockTool clock(&display);
    BubbleGame bubbles(&display, nullptr);
    PaintGame paint(&display);
    MusicBoxGame music(&display);
    XylophoneGame xylo(&display);
    TiltBallGame ball(&display, nullptr);
    BlockStackGame blocks(&display);
    ToyShelf shelf(&display, &animal, &transport, &dots, &puzzle, &clock, &bubbles, &paint, &music,
                   &xylo, &ball, &blocks);
    animal.Initialize();
    transport.Initialize();
    dots.Initialize();
    puzzle.Initialize();
    clock.Initialize();
    bubbles.Initialize();
    paint.Initialize();
    music.Initialize();
    xylo.Initialize();
    ball.Initialize();
    blocks.Initialize();
    shelf.Initialize();
    Advance(100);
    auto layer = lv_layer_top();
    lv_obj_update_layout(layer);
    lv_obj_t* toy = nullptr;
    const uint32_t count = lv_obj_get_child_count(layer);
    for (uint32_t i = 0; i < count; ++i) {
        auto child = lv_obj_get_child(layer, i);
        if (!lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_child_count(child) > 0) {
            auto label = lv_obj_get_child(child, 0);
            if (lv_obj_check_type(label, &lv_label_class) &&
                std::string(lv_label_get_text(label)) == "玩具")
                toy = child;
        }
    }
    assert(toy);
    assert(lv_obj_get_x(toy) == 8 && lv_obj_get_y(toy) == display.GetTopBarBottom() + 6);
    assert(lv_obj_get_width(toy) == 96 && lv_obj_get_height(toy) == 44);
    lv_area_t bounds;
    lv_obj_get_coords(toy, &bounds);
    assert(bounds.y1 >= display.GetTopBarBottom());
    assert(bounds.y2 < 200);
    int visible_home = 0;
    for (uint32_t i = 0; i < count; ++i) {
        auto child = lv_obj_get_child(layer, i);
        if (!lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_width(child) == 320 &&
            lv_obj_get_height(child) == 240)
            continue;
        if (!lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_y(child) < 200)
            ++visible_home;
    }
    assert(visible_home == 1);

    auto caption = lv_obj_create(layer);
    lv_obj_set_size(caption, 320, 40);
    lv_obj_set_pos(caption, 0, 200);
    lv_obj_set_style_pad_all(caption, 0, 0);
    lv_obj_set_style_border_width(caption, 0, 0);
    auto text = lv_label_create(caption);
    lv_label_set_text(text, "XiaoZhi reply: ABCDEFGHIJKLMNOP");
    lv_obj_center(text);
    const char* out = argc > 1 ? argv[1] : ".";
    char path[256];
    snprintf(path, sizeof(path), "%s/chat-toy-entry.ppm", out);
    Snapshot(path);

    Click(toy);
    Advance(100);
    assert(shelf.IsVisible());
    auto panel = lv_obj_get_child(layer, count);
    // The shelf panel is the last created overlay before the caption.
    for (uint32_t i = 0; i < lv_obj_get_child_count(layer); ++i) {
        auto child = lv_obj_get_child(layer, i);
        if (!lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_width(child) == 320 &&
            lv_obj_get_height(child) == 240)
            panel = child;
    }
    auto tile0 = lv_obj_get_child(panel, 2);
    assert(std::string(lv_label_get_text(lv_obj_get_child(tile0, 1))) == "动物");
    snprintf(path, sizeof(path), "%s/shelf-page-0.ppm", out);
    Snapshot(path);

    auto next = lv_obj_get_child(panel, 7);
    Click(next);
    Advance(40);
    assert(shelf.page() == 1);
    snprintf(path, sizeof(path), "%s/shelf-page-1.ppm", out);
    Snapshot(path);
    Click(next);
    Advance(40);
    assert(shelf.page() == 2);
    tile0 = lv_obj_get_child(panel, 2);
    assert(std::string(lv_label_get_text(lv_obj_get_child(tile0, 1))) == "小木琴");
    auto tile2 = lv_obj_get_child(panel, 4);
    assert(std::string(lv_label_get_text(lv_obj_get_child(tile2, 1))) == "积木");
    snprintf(path, sizeof(path), "%s/shelf-page-2.ppm", out);
    Snapshot(path);

    auto input = lv_indev_create();
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, [](lv_indev_t*, lv_indev_data_t* data) {
        data->point = finger;
        data->state = finger_state;
    });
    finger = {200, 90};
    finger_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(input);
    Advance(20);
    finger = {80, 90};
    lv_indev_read(input);
    Advance(20);
    finger_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(input);
    Advance(40);
    assert(shelf.page() == 0);

    auto first_tile = lv_obj_get_child(panel, 2);
    lv_obj_send_event(first_tile, LV_EVENT_PRESSED, nullptr);
    Click(first_tile);
    Advance(80);
    assert(animal.IsVisible());
    assert(!shelf.IsVisible());
    animal.RequestExit();
    Advance(120);
    assert(!animal.IsVisible());
    assert(shelf.IsVisible());
    assert(shelf.page() == 0);

    Click(next);
    Advance(40);
    assert(shelf.page() == 1);
    clock.RequestEnter();
    Advance(80);
    assert(clock.IsVisible());
    clock.RequestExit();
    Advance(120);
    assert(shelf.IsVisible());
    assert(shelf.page() == 1);

    auto back = lv_obj_get_child(panel, 1);
    Click(back);
    Advance(80);
    assert(!shelf.IsVisible());
    assert(!lv_obj_has_flag(toy, LV_OBJ_FLAG_HIDDEN));
    lv_indev_delete(input);
    puts("Toy shelf home entry, pages, swipe, return-to-shelf and chat-back checks passed.");
}

#include <cassert>
#include <cstdio>

#include "application.h"
#include "block_stack_game.h"
#include "block_stack_logic.h"

static const char* output_dir = ".";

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

int main(int argc, char** argv) {
    if (argc > 1)
        output_dir = argv[1];
    assert(BlockStackLogic::NearTower(160));
    assert(!BlockStackLogic::NearTower(20));
    assert(BlockStackLogic::ClampOffset(40) == 18);
    assert(BlockStackLogic::WobbleAt(0, 10) == 12);
    assert(BlockStackLogic::WobbleAt(600, 10) == 0);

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

    Display display;
    BlockStackGame game(&display);
    game.Initialize();
    game.DebugEnter();
    assert(game.IsVisible());
    Snapshot("blocks-idle");

    game.DebugPlace(0, 0);
    game.DebugPlace(1, 0);
    game.DebugPlace(2, 0);
    assert(game.stacked() == 3);
    Snapshot("blocks-stacked");

    game.DebugPlace(3, 12);
    game.DebugWobble(0);
    Snapshot("blocks-wobble");

    game.RequestExit();
    Application::GetInstance().Flush();
    assert(!game.IsVisible());
    std::puts("block_check ok");
    return 0;
}

#pragma once

#include <algorithm>

#include "display.h"
#include "lvgl.h"

// This board has a 320 x 240 display. Keep the bottom 40 pixels free for
// XiaoZhi replies, including the theme font and subtitle padding.
inline constexpr int kHomeEntryRows = 5;
inline constexpr int kHomeEntryWidth = 72;
inline constexpr int kHomeEntryRightX = 240;
inline constexpr int kHomeEntryLeftX = 164;
inline constexpr int kHomeToyW = 160;
inline constexpr int kHomeToyH = 60;
inline constexpr int kHomeToyX = (320 - kHomeToyW) / 2;
inline constexpr int kHomeToyY = 136;

inline bool& ToyShelfOwnsHome() {
    static bool owns = false;
    return owns;
}

inline lv_obj_t** HomeEntrySlots() {
    static lv_obj_t* slots[16] = {};
    return slots;
}

inline int& HomeEntryCount() {
    static int count = 0;
    return count;
}

inline void RegisterHomeEntry(lv_obj_t* entry) {
    if (!entry)
        return;
    auto* slots = HomeEntrySlots();
    for (int i = 0; i < HomeEntryCount(); ++i) {
        if (slots[i] == entry)
            return;
    }
    if (HomeEntryCount() < 16)
        slots[HomeEntryCount()++] = entry;
}

inline void HideRegisteredHomeEntries() {
    auto* slots = HomeEntrySlots();
    for (int i = 0; i < HomeEntryCount(); ++i) {
        if (slots[i])
            lv_obj_add_flag(slots[i], LV_OBJ_FLAG_HIDDEN);
    }
}

inline void RevealHomeEntry(lv_obj_t* entry) {
    if (!entry)
        return;
    if (ToyShelfOwnsHome())
        lv_obj_add_flag(entry, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_remove_flag(entry, LV_OBJ_FLAG_HIDDEN);
}

inline void PositionHomeEntry(lv_obj_t* entry, Display* display, int row, int column = 1) {
    if (!entry)
        return;
    RegisterHomeEntry(entry);
    if (ToyShelfOwnsHome()) {
        lv_obj_add_flag(entry, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const int top = display->GetTopBarBottom() + 4;
    const int height = std::min(32, (200 - top - 4 * 3) / kHomeEntryRows);
    lv_obj_set_size(entry, kHomeEntryWidth, height);
    lv_obj_set_x(entry, column <= 0 ? kHomeEntryLeftX : kHomeEntryRightX);
    lv_obj_set_y(entry, top + row * (height + 3));
}

inline void PositionToyEntry(lv_obj_t* entry) {
    if (!entry)
        return;
    lv_obj_set_pos(entry, kHomeToyX, kHomeToyY);
    lv_obj_set_size(entry, kHomeToyW, kHomeToyH);
}

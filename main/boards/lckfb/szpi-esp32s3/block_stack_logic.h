#pragma once

#include <cstdint>

// Toddler block stacking rules. A crooked block wobbles, then settles.
// The tower never falls over.
namespace BlockStackLogic {

constexpr int kMaxStack = 4;
constexpr int kCenterX = 160;
constexpr int kPlaceSlop = 64;
constexpr int kWobblePx = 10;

inline int ClampOffset(int offset) {
    if (offset > 18)
        return 18;
    if (offset < -18)
        return -18;
    return offset;
}

inline bool NearTower(int x) {
    const int dx = x - kCenterX;
    return dx > -kPlaceSlop && dx < kPlaceSlop;
}

inline int WobbleAt(uint32_t elapsed_ms, int offset) {
    if (offset == 0)
        return 0;
    const int step = int(elapsed_ms / 90);
    if (step >= 6)
        return 0;
    constexpr int kWave[6] = {12, -9, 7, -4, 2, 0};
    const int wave = kWave[step];
    return offset > 0 ? wave : -wave;
}

}  // namespace BlockStackLogic

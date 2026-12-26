#pragma once
#include "glass_scope.h"
#include <cstdint>

namespace lume::material {
constexpr bool UsesAutomaticInk(uint32_t scope) {
    using namespace lume::platform::windows::glass_scope;
    switch (KindOf(scope)) {
    case Calendar: case Clock: case Countdown: case Pomodoro: case Performance: return true;
    default: return false;
    }
}

// Nine premultiplied BGRA samples inside this lens. Ignore transparent
// transitions and leave a dead band so video near mid-grey doesn't flicker.
inline bool DarkInk(const uint32_t* pixels, bool previous) {
    unsigned total = 0, count = 0;
    for (int i = 0; i < 9; ++i) {
        const auto p = pixels[i];
        if ((p >> 24) < 240) continue;
        total += 54 * ((p >> 16) & 255) + 183 * ((p >> 8) & 255) + 19 * (p & 255);
        ++count;
    }
    if (count < 5) return previous;
    return total >= count * 256 * (previous ? 117u : 143u);
}
}

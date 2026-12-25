#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace desktop_layout_probe {
struct Point { long x, y; };
struct Rect { long left, top, right, bottom; };
inline bool Same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
inline bool Same(Rect a, Rect b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}
inline long Mod(long value, long step) {
    const long result = value % step;
    return result < 0 ? result + step : result;
}

// Explorer reports desktop positions and grid spacing in view-client pixels.
// The probe conservatively reserves an entire cell around its targets; snap
// alignment, if enabled, must have an observed, common grid origin. No partial
// plan is returned if an item would not fit.
inline std::optional<std::vector<Point>> RightLayout(Rect work, Point spacing,
    const std::vector<Point>& current, bool snap) {
    if (spacing.x <= 0 || spacing.y <= 0 || work.right <= work.left || work.bottom <= work.top)
        return {};
    if (current.empty()) return std::vector<Point>{};
    const long xPhase = snap ? Mod(current.front().x, spacing.x) : 0;
    const long yPhase = snap ? Mod(current.front().y, spacing.y) : 0;
    if (snap && std::any_of(current.begin(), current.end(), [&](Point p) {
            return Mod(p.x, spacing.x) != xPhase || Mod(p.y, spacing.y) != yPhase;
        })) return {};
    const long right = work.right - spacing.x;
    const long bottom = work.bottom - spacing.y;
    const long left = work.left + spacing.x;
    const long top = work.top + spacing.y;
    const long firstX = snap ? right - Mod(right - xPhase, spacing.x) : right;
    const long firstY = snap ? top + Mod(yPhase - top, spacing.y) : top;
    std::vector<Point> result;
    result.reserve(current.size());
    for (long x = firstX; x >= left; x -= spacing.x) {
        for (long y = firstY; y <= bottom; y += spacing.y) {
            result.push_back({x, y});
            if (result.size() == current.size()) return result;
        }
    }
    return {};
}
}

#pragma once
#include "core/dock/dock_model.h"
#include "platform/windows/display_monitors.h"
#include <cstddef>
#include <optional>
#include <vector>

namespace lume::platform::windows {
class DockSummonEdge {
public:
    // A reserved strip (usually the Windows taskbar) keeps its whole hit
    // area. On that side the trigger is a narrow band in the work area.
    static bool Occupied(const DisplayMonitor& screen, dock::Edge edge) {
        if (IsRectEmpty(&screen.work)) return false;
        switch (edge) {
        case dock::Edge::Bottom: return screen.work.bottom < screen.bounds.bottom;
        case dock::Edge::Top: return screen.work.top > screen.bounds.top;
        case dock::Edge::Left: return screen.work.left > screen.bounds.left;
        case dock::Edge::Right: return screen.work.right < screen.bounds.right;
        }
        return false;
    }

    static bool AtEdge(POINT point, const DisplayMonitor& screen, dock::Edge edge, bool monitorOnly = false) {
        const bool occupied = !monitorOnly && Occupied(screen, edge);
        const auto& bounds = occupied ? screen.work : screen.bounds;
        const LONG depth = occupied ? 4 : 1;
        if (!PtInRect(&screen.bounds, point) || !PtInRect(&bounds, point)) return false;
        switch (edge) {
        case dock::Edge::Bottom: return bounds.bottom - point.y <= depth;
        case dock::Edge::Top: return point.y - bounds.top < depth;
        case dock::Edge::Left: return point.x - bounds.left < depth;
        case dock::Edge::Right: return bounds.right - point.x <= depth;
        }
        return false;
    }

    // Include the corridor from the edge to the icons, but never a different
    // monitor. Returning anywhere in this area resets the leave dwell.
    static bool InRevealZone(POINT point, RECT bar, const RECT& screen, dock::Edge edge) {
        if (!PtInRect(&screen, point) || IsRectEmpty(&bar)) return false;
        InflateRect(&bar, 24, 24);
        switch (edge) {
        case dock::Edge::Bottom: bar.bottom = screen.bottom; break;
        case dock::Edge::Top: bar.top = screen.top; break;
        case dock::Edge::Left: bar.left = screen.left; break;
        case dock::Edge::Right: bar.right = screen.right; break;
        }
        return PtInRect(&bar, point) != FALSE;
    }

    void Reset(std::optional<POINT> point, const std::vector<DisplayMonitor>& screens, dock::Edge edge,
               bool includeMonitorEdge = false) {
        touching_ = !point || Target(*point, screens, edge, includeMonitorEdge).has_value();
    }

    std::optional<std::size_t> Move(POINT point, const std::vector<DisplayMonitor>& screens, dock::Edge edge,
                                    bool includeMonitorEdge = false) {
        const auto target = Target(point, screens, edge, includeMonitorEdge);
        const bool entered = target.has_value() && !touching_;
        touching_ = target.has_value();
        return entered ? target : std::nullopt;
    }

private:
    static std::optional<std::size_t> Target(POINT point, const std::vector<DisplayMonitor>& screens,
                                              dock::Edge edge, bool includeMonitorEdge) {
        for (std::size_t slot = 0; slot < screens.size(); ++slot)
            if (AtEdge(point, screens[slot], edge) || (includeMonitorEdge && AtEdge(point, screens[slot], edge, true)))
                return slot;
        return std::nullopt;
    }

    bool touching_ = true;
};
}  // namespace lume::platform::windows

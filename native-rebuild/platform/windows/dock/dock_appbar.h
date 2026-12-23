#pragma once

#include "core/dock/dock_model.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <optional>

namespace lume::platform::windows {
// Only the cross-axis edge is replaced by our own reservation. The remaining
// work area still reflects Windows and other appbars on this monitor.
inline RECT DockAppBarAnchor(RECT work, const RECT& strip, dock::Edge edge) {
    switch (edge) {
    case dock::Edge::Bottom: work.bottom = strip.bottom; break;
    case dock::Edge::Top: work.top = strip.top; break;
    case dock::Edge::Left: work.left = strip.left; break;
    case dock::Edge::Right: work.right = strip.right; break;
    }
    return work;
}

class DockAppBar final {
public:
    static constexpr UINT Notification = WM_APP + 0x7c5;
    DockAppBar() = default;
    DockAppBar(const DockAppBar&) = delete;
    DockAppBar& operator=(const DockAppBar&) = delete;
    ~DockAppBar() { Reset(); }
    bool Registered() const { return window_ != nullptr; }
    void Reset() {
        if (!window_) return;
        APPBARDATA data{sizeof(data)};
        data.hWnd = window_;
        window_ = nullptr;
        proposed_.reset();
        positionPending_ = false;
        SHAppBarMessage(ABM_REMOVE, &data);
    }
    std::optional<RECT> Reserve(HWND window, const RECT& monitor, dock::Edge edge, LONG depth, LONG minimumDepth) {
        if (window_ && window_ != window) Reset();
        // Do not enter the synchronous shell registration/position calls
        // while Explorer's taskbar is absent or already hung at sign-in.
        const HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (!taskbar || !SendMessageTimeoutW(taskbar, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, 75, nullptr)) {
            if (proposed_ && edge_ == edge && Fits(approved_, monitor, edge, minimumDepth)) return approved_;
            return {};
        }
        APPBARDATA data{sizeof(data)};
        data.hWnd = window;
        if (!window_) {
            data.uCallbackMessage = Notification;
            if (!SHAppBarMessage(ABM_NEW, &data)) return {};
            window_ = window;
        }
        switch (edge) {
        case dock::Edge::Bottom: data.uEdge = ABE_BOTTOM; break;
        case dock::Edge::Top: data.uEdge = ABE_TOP; break;
        case dock::Edge::Left: data.uEdge = ABE_LEFT; break;
        case dock::Edge::Right: data.uEdge = ABE_RIGHT; break;
        }
        const auto resize = [&] {
            switch (edge) {
            case dock::Edge::Bottom: data.rc.top = std::max(monitor.top, data.rc.bottom - depth); break;
            case dock::Edge::Top: data.rc.bottom = std::min(monitor.bottom, data.rc.top + depth); break;
            case dock::Edge::Left: data.rc.right = std::min(monitor.right, data.rc.left + depth); break;
            case dock::Edge::Right: data.rc.left = std::max(monitor.left, data.rc.right - depth); break;
            }
        };
        data.rc = monitor;
        resize();
        if (!SHAppBarMessage(ABM_QUERYPOS, &data)) { Reset(); return {}; }
        // QUERYPOS can change both corners; reapply the requested thickness
        // on the negotiated edge without extending outside the monitor.
        resize();
        if (!Fits(data.rc, monitor, edge, minimumDepth)) { Reset(); return {}; }
        if (proposed_ && edge_ == edge && EqualRect(&data.rc, &*proposed_) &&
            Fits(approved_, monitor, edge, minimumDepth)) return approved_;
        const auto proposed = data.rc;
        if (!SHAppBarMessage(ABM_SETPOS, &data) || !Fits(data.rc, monitor, edge, minimumDepth)) {
            Reset();
            return {};
        }
        proposed_ = proposed;
        approved_ = data.rc;
        edge_ = edge;
        positionPending_ = true;
        return approved_;
    }
    // The reserved strip changes with settings, not during icon animation.
    // Tell Explorer once the bar has actually moved into a changed strip.
    void LayoutPresented() {
        if (!positionPending_ || !window_) return;
        positionPending_ = false;
        APPBARDATA data{sizeof(data)};
        data.hWnd = window_;
        SHAppBarMessage(ABM_WINDOWPOSCHANGED, &data);
    }

private:
    static bool Fits(const RECT& strip, const RECT& screen, dock::Edge edge, LONG minimumDepth) {
        if (IsRectEmpty(&strip) || strip.left < screen.left || strip.top < screen.top ||
            strip.right > screen.right || strip.bottom > screen.bottom) return false;
        const LONG thickness = dock::Vertical(edge) ? strip.right - strip.left : strip.bottom - strip.top;
        return thickness >= minimumDepth;
    }

    HWND window_ = nullptr;
    std::optional<RECT> proposed_;
    RECT approved_{};
    dock::Edge edge_ = dock::Edge::Bottom;
    bool positionPending_ = false;
};
}  // namespace lume::platform::windows

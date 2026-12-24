#include "platform/windows/dock/dock_desktop_layer.h"
#include "platform/windows/widget_ui/desktop_level.h"

namespace lume::platform::windows {
namespace {
constexpr UINT Flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
bool Topmost(HWND window) {
    return (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}
void Position(HWND window, HWND after, bool show) {
    desktop_level::PlacementScope placement(window);
    SetWindowPos(window, after, 0, 0, 0, 0, Flags | (show ? SWP_SHOWWINDOW : 0));
}
}  // namespace

bool DockDesktopLayer::Start(HWND icons, HWND bar) {
    if (!window_layer::Register(icons, window_layer::Kind::Dock) ||
        !window_layer::Register(bar, window_layer::Kind::Dock, icons)) return false;
    icons_ = icons;
    bar_ = bar;
    return true;
}
void DockDesktopLayer::Stop() {
    // DockWindow destroys both HWNDs next. WM_NCDESTROY drops their policy
    // entries, including any summon, without showing them again on shutdown.
    icons_ = bar_ = nullptr;
    covered_ = false;
}
void DockDesktopLayer::Place() {
    if (!icons_ || !bar_) return;
    using namespace window_layer;
    if (enabled) context = ReadContext();
    Apply(icons_);
    Apply(bar_);
    covered_ = Suppressed(icons_) || Suppressed(bar_);
    if (covered_) {
        // The shared guard already hid both windows. Yield the AppBar band
        // once, without unregistering its independent work-area reservation.
        if (Topmost(bar_)) Position(bar_, HWND_BOTTOM, false);
        if (Topmost(icons_)) Position(icons_, HWND_BOTTOM, false);
        return;
    }
    if (IsIconic(icons_) || IsIconic(bar_)) {
        if (!desktop_level::DesktopForeground() && !Summoned()) return;
        for (HWND window : {icons_, bar_})
            if (IsIconic(window)) ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    // Never race other topmost tools for the front. Repair only lost band,
    // order or visibility, including after Win+D and Explorer recreation.
    // Explicitly establish both topmost bands before placing relatives.
    // In particular, positioning a normal HWND after the last topmost HWND
    // does not reliably promote it on the Windows isolated desktop.
    const bool establishBar = !Topmost(bar_);
    if (establishBar) Position(bar_, HWND_TOPMOST, false);
    if (establishBar || !Topmost(icons_) || !IsWindowVisible(icons_))
        Position(icons_, HWND_TOPMOST, !IsWindowVisible(icons_));
    if (Suppressed(icons_) || !Topmost(icons_)) return;
    if (establishBar || !IsWindowVisible(bar_) || GetWindow(icons_, GW_HWNDNEXT) != bar_) {
        Position(bar_, icons_, !IsWindowVisible(bar_));
        desktop_level::KeepOwnedGlassBelow(bar_);
    }
}
bool DockDesktopLayer::Summoned() const {
    const auto found = window_layer::windows.find(icons_);
    return found != window_layer::windows.end() && found->second.dockSummon != window_layer::DockSummon::None;
}
bool DockDesktopLayer::Summon(bool allowFullscreen) {
    if (!icons_ || !bar_) return false;
    using namespace window_layer;
    if (enabled) context = ReadContext();
    auto& root = window_layer::windows.at(icons_);
    RECT bounds{};
    GetWindowRect(icons_, &bounds);
    const bool fullscreen = allowFullscreen && std::any_of(context.fullscreen.begin(), context.fullscreen.end(),
        [&](const RECT& display) { return Intersects(bounds, display); });
    root.dockSummon = fullscreen ? DockSummon::Fullscreen : DockSummon::Normal;
    root.summonedFullscreen = context.foreground;
    Place();
    if (!covered_ && IsWindowVisible(icons_) && IsWindowVisible(bar_)) return true;
    Restore();
    return false;
}
void DockDesktopLayer::Restore() {
    if (!icons_) return;
    auto& root = window_layer::windows.at(icons_);
    root.dockSummon = window_layer::DockSummon::None;
    root.summonedFullscreen = nullptr;
    Place();
}
}  // namespace lume::platform::windows

#pragma once
#include <windows.h>

namespace lume::platform::windows {
// The shared watcher decides protection. Only this controller orders the
// toolbar pair. Hover, drag and menus inherit its band through their owner.
class DockDesktopLayer final {
public:
    static constexpr UINT Message = WM_APP + 0x7c2;
    bool Start(HWND icons, HWND bar);
    void Stop();
    void Place();
    bool Summon(bool allowFullscreen);
    void Restore();
    bool Summoned() const;
    bool Covered() const { return covered_; }
private:
    HWND icons_ = nullptr, bar_ = nullptr;
    bool covered_ = false;
};
}  // namespace lume::platform::windows

#pragma once
#include "platform/windows/control_center/system_controls.h"
#include "platform/windows/display_monitors.h"
#include <functional>
#include <memory>

namespace lume::platform::windows {
enum class StatusBarAction { Network, Volume, Battery, Input, Clock, ControlCenter, Tray };
class StatusBar final {
public:
    using Activate = std::function<void(StatusBarAction, HWND, RECT)>;
    StatusBar(HINSTANCE, Activate);
    ~StatusBar();
    StatusBar(const StatusBar&) = delete;
    StatusBar& operator=(const StatusBar&) = delete;
    bool Configure(const DisplayMonitor&, bool reserve);
    static void SetEnglish(bool english);
    void Update(const control_center::State&, const std::wstring& input);
    void Stop();
    HWND Handle() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

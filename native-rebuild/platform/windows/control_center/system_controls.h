#pragma once
#include <windows.h>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace lume::platform::windows::control_center {
// Every control reports whether this computer has it; the panel hides or
// explains what is missing instead of failing. All functions block (DDC/CI,
// WinRT radios, tethering) and belong on a worker thread with COM initialized.
struct Choice { std::wstring id, name; };
struct Radio { bool available = false, on = false; };
struct State {
    Radio wifi, bluetooth;
    std::optional<bool> wifiAdapter; // unknown when adapter enumeration failed
    bool wifiConnected = false;   // active Wi-Fi adapter, even if SSID is unavailable
    std::wstring ssid;            // Wi-Fi name when accessible
    int signal = 0;               // 0-100
    bool ethernet = false;        // a wired connection is up
    // Mobile hotspot. available=false: reason explains (no network, unsupported).
    bool hotspotAvailable = false, hotspotOn = false;
    std::wstring hotspotReason;
    // Lume's airplane mode: every radio off. Windows has no public API for the
    // system airplane switch; available needs at least one radio.
    bool airplaneAvailable = false, airplaneOn = false;
    bool audioAvailable = false, muted = false;
    int volume = 0;               // 0-100
    std::wstring output;          // default render endpoint id
    std::vector<Choice> outputs;
    bool brightnessAvailable = false;
    int brightness = 0;           // 0-100 of the selected display
    std::wstring display;         // GDI device name, for example \\.\DISPLAY1
    std::vector<Choice> displays; // only displays whose brightness can be set
    bool batteryAvailable = false, charging = false;
    int battery = 0;
};
// display: selected display (empty picks the first adjustable one).
// readBrightness=false keeps the cached value (DDC/CI reads are slow).
State Read(const std::wstring& display, bool readBrightness);
// A bounded, cheap status-bar snapshot: no radios, SSID, DDC, WMI,
// endpoint enumeration, tethering or Bluetooth discovery.
State ReadStatus();
bool SetRadio(bool wifi, bool on);
bool SetAirplane(bool on);
bool SetHotspot(bool on);
bool SetVolume(int percent);
bool SetMute(bool muted);
bool SetOutput(const std::wstring& id);
bool SetBrightness(const std::wstring& display, int percent);
// Live app icons advertised by Explorer's UI Automation provider. Only
// returned identities can be invoked; reacquire and compare at click time.
struct TrayApp {
    HWND taskbar = nullptr;
    DWORD explorerPid = 0;
    std::vector<int> runtimeId;
    std::wstring name;
};
std::vector<TrayApp> ReadVisibleTrayApps();
bool InvokeVisibleTrayApp(const TrayApp&, bool contextMenu);
enum class TrayPlacement { Above, Below, Left, Right };
// Toggle Explorer’s native overflow. The anchor is in physical screen pixels;
// use the Dock monitor even when the gap crosses a monitor boundary.
bool TrayOverflowVisible();
bool ToggleTrayOverflow(POINT anchor, TrayPlacement placement = TrayPlacement::Below, HMONITOR targetMonitor = nullptr);
}  // namespace lume::platform::windows::control_center

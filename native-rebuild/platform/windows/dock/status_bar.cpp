#include "platform/windows/dock/status_bar.h"
#include "platform/windows/dock/dock_appbar.h"
#include "platform/windows/widget_ui/window_layer_policy.h"
#include "platform/windows/diagnostics/runtime_log.h"
#include <shellscalingapi.h>
#include <windowsx.h>
#include <algorithm>
#include <atomic>
#include <utility>
#include <vector>

namespace lume::platform::windows {
namespace {
constexpr wchar_t kClass[] = L"GlimmStatusBar";
constexpr UINT kLayout = WM_APP + 0x791;
constexpr LONG kHeight = 30;
UINT ExplorerCreated() { static const auto msg = RegisterWindowMessageW(L"TaskbarCreated"); return msg; }
std::wstring ClockText() {
    wchar_t date[80]{}, time[32]{};
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, nullptr, nullptr, date, ARRAYSIZE(date), nullptr);
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, nullptr, nullptr, time, ARRAYSIZE(time));
    return std::wstring(date) + L"  " + time;
}
std::atomic_bool english{false};
bool English() { return english.load(); }
bool DarkTheme() {
    DWORD value = 0, size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS || value == 0;
}
}
struct StatusBar::Impl {
    HINSTANCE instance;
    Activate activate;
    HWND window = nullptr;
    UINT restackMessage = 0;
    DockAppBar reservation;
    DisplayMonitor display;
    bool reserve = false, layingOut = false, queued = false, dark = true, en = false;
    bool regionReady = false, lastRegionReserve = false;
    LONG regionWidth = 0, regionHeight = 0;
    unsigned dpi = 96;
    HFONT font = nullptr;
    control_center::State state{};
    std::wstring input, clock;
    struct Cell { StatusBarAction action; RECT bounds; };
    std::vector<Cell> cells;
    Impl(HINSTANCE owner, Activate action):instance(owner),activate(std::move(action)) {}
    ~Impl() { Stop(); }
    void Stop() {
        reservation.Reset();
        if (window) { DestroyWindow(window); window = nullptr; }
        if (font) { DeleteObject(font); font = nullptr; }
        cells.clear();
        regionReady=false;
    }
    bool Create(const RECT& bounds) {
        WNDCLASSW wc{};
        wc.hInstance = instance; wc.lpfnWndProc = Procedure; wc.lpszClassName = kClass;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        restackMessage=window_layer::RestackMessage();
        window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, kClass,
            L"Glimm status bar", WS_POPUP, bounds.left, bounds.top, 1, 1, nullptr, nullptr, instance, this);
        if (!window) return false;
        // Dock's existing policy handles exclusive fullscreen and selected games.
        if (!window_layer::Register(window, window_layer::Kind::Dock)) { Stop(); return false; }
        return true;
    }
    void QueueLayout() {
        if (!window || queued) return;
        queued = PostMessageW(window, kLayout, 0, 0) != FALSE;
    }
    bool Layout() {
        if (layingOut || !window) return window != nullptr;
        layingOut = true;
        const auto finish = [&](bool ok) { layingOut = false; return ok; };
        const POINT center{display.bounds.left + (display.bounds.right-display.bounds.left)/2,
                            display.bounds.top + (display.bounds.bottom-display.bounds.top)/2};
        const HMONITOR monitor = MonitorFromPoint(center, MONITOR_DEFAULTTONULL);
        MONITORINFO info{sizeof(info)};
        if (!monitor || !GetMonitorInfoW(monitor, &info)) {
            reservation.Reset();
            ShowWindow(window, SW_HIDE);
            return finish(false);
        }
        UINT x = 96, y = 96;
        if (FAILED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y)) || !x) x = 96;
        if (x != dpi || !font) {
            dpi = x;
            if (font) DeleteObject(font);
            font = CreateFontW(-MulDiv(13, static_cast<int>(dpi), 96), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        }
        const LONG height = MulDiv(kHeight, static_cast<int>(dpi), 96);
        RECT target = info.rcWork;
        if (reserve) {
            const auto strip = reservation.Reserve(window, info.rcMonitor, dock::Edge::Top, height, height);
            if (strip) target = *strip;
            else {
                // Explorer is unavailable. Never cover a maximum-size window
                // while pretending to reserve space; retry at the next refresh.
                ShowWindow(window, SW_HIDE);
                return finish(false);
            }
        } else {
            reservation.Reset();
            target.bottom = target.top + height;
        }
        const LONG width=target.right-target.left, thickness=target.bottom-target.top;
        if (!regionReady || regionWidth!=width || regionHeight!=thickness || lastRegionReserve!=reserve) {
            // Floating mode is a narrow status area: leave the entire central
            // strip physically transparent to the existing Dynamic Island.
            // Reserved mode remains a continuous full-width menu bar.
            const HRGN region=reserve?nullptr:CreateRectRgn(width*3/5,0,width,thickness);
            if (!reserve && !region) return finish(false);
            if (!SetWindowRgn(window,region,TRUE)) { if(region)DeleteObject(region); return finish(false); }
            regionReady=true; lastRegionReserve=reserve; regionWidth=width; regionHeight=thickness;
        }
        RECT previous{};
        GetWindowRect(window, &previous);
        // Never reassert topmost during fullscreen protection; the common
        // policy sends RestackMessage when this surface may appear again.
        if (!window_layer::Suppressed(window) && (!EqualRect(&previous,&target) || !IsWindowVisible(window))) {
            if (!SetWindowPos(window, HWND_TOPMOST, target.left, target.top, target.right-target.left,
                              target.bottom-target.top, SWP_NOACTIVATE | SWP_SHOWWINDOW)) return finish(false);
            if (!IsWindowVisible(window) && !window_layer::Suppressed(window)) ShowWindow(window, SW_SHOWNOACTIVATE);
            reservation.LayoutPresented();
        }
        if (!EqualRect(&previous,&target)) InvalidateRect(window, nullptr, FALSE);
        return finish(true);
    }
    bool Configure(const DisplayMonitor& monitor, bool shouldReserve) {
        const bool changed = !EqualRect(&display.bounds, &monitor.bounds) || !EqualRect(&display.work, &monitor.work) || reserve != shouldReserve;
        display = monitor;
        if (reserve && !shouldReserve) reservation.Reset();
        reserve = shouldReserve;
        if (!window && !Create(monitor.bounds)) return false;
        // Re-read work area only on a real layout change. Also retry a
        // failed reservation without spinning during fullscreen suppression.
        if (changed || (reserve && !reservation.Registered()) ||
            (!IsWindowVisible(window) && !window_layer::Suppressed(window))) return Layout();
        return true;
    }
    void Update(const control_center::State& snapshot, const std::wstring& language) {
        const auto nextClock = ClockText();
        const bool nextDark = DarkTheme();
        const bool nextEn = English();
        const bool changed = clock != nextClock || dark != nextDark || en != nextEn || input != language ||
            state.wifiConnected != snapshot.wifiConnected || state.ethernet != snapshot.ethernet ||
            state.audioAvailable != snapshot.audioAvailable || state.volume != snapshot.volume ||
            state.muted != snapshot.muted || state.batteryAvailable != snapshot.batteryAvailable ||
            state.battery != snapshot.battery || state.charging != snapshot.charging ||
            state.wifiAdapter != snapshot.wifiAdapter;
        state = snapshot; input = language; clock = nextClock; dark = nextDark; en = nextEn;
        if (changed && window) InvalidateRect(window, nullptr, FALSE);
    }
    void Paint() {
        PAINTSTRUCT ps{};
        const HDC dc = BeginPaint(window, &ps);
        if (!dc) return;
        RECT client{};
        GetClientRect(window, &client);
        HIGHCONTRASTW contrast{sizeof(contrast)};
        const bool highContrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0) &&
            (contrast.dwFlags&HCF_HIGHCONTRASTON);
        const auto background = highContrast ? GetSysColor(COLOR_WINDOW) : dark ? RGB(27, 29, 34) : RGB(239, 241, 245);
        const auto foreground = highContrast ? GetSysColor(COLOR_WINDOWTEXT) : dark ? RGB(245, 246, 248) : RGB(24, 25, 29);
        const auto brush = CreateSolidBrush(background);
        FillRect(dc, &client, brush);
        DeleteObject(brush);
        const auto old = font ? SelectObject(dc, font) : nullptr;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, foreground);
        cells.clear();
        const int padding = MulDiv(9, static_cast<int>(dpi), 96);
        LONG right = client.right - padding;
        // Leave the center clear for the existing Dynamic Island, even if
        // the remaining side is narrow. Status items collapse before overlap.
        const LONG leftLimit = client.right * 3 / 5;
        auto append = [&](StatusBarAction action, const std::wstring& value) {
            if (value.empty()) return true;
            SIZE size{};
            if (!GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()), &size)) return false;
            const LONG width = size.cx + 2*padding;
            if (right - width < leftLimit) return false;
            const RECT bounds{right-width, 0, right, client.bottom};
            RECT text = bounds;
            text.left += padding; text.right -= padding;
            DrawTextW(dc, value.c_str(), static_cast<int>(value.size()), &text, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            cells.push_back({action,bounds});
            right -= width;
            return true;
        };
        append(StatusBarAction::Clock, clock);
        append(StatusBarAction::Tray, L"▾");
        append(StatusBarAction::ControlCenter, English() ? L"Controls" : L"控制中心");
        append(StatusBarAction::Input, input);
        if (state.audioAvailable) append(StatusBarAction::Volume, state.muted ? (English()?L"Muted":L"静音") : L"♫ "+std::to_wstring(state.volume)+L"%");
        if (state.batteryAvailable) append(StatusBarAction::Battery, (state.charging ? L"⚡ " : L"")+std::to_wstring(state.battery)+L"%");
        if (state.wifiAdapter.has_value()) append(StatusBarAction::Network,
            state.ethernet ? (English()?L"Ethernet":L"以太网") : state.wifiConnected ? L"Wi-Fi" : (English()?L"Network":L"网络"));
        if (old) SelectObject(dc, old);
        EndPaint(window, &ps);
    }
    void Click(POINT point) {
        const auto found = std::find_if(cells.begin(),cells.end(),[&](const auto& cell){return PtInRect(&cell.bounds,point);});
        if (found == cells.end() || !activate || window_layer::Suppressed(window)) return;
        RECT bounds = found->bounds;
        MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&bounds), 2);
        activate(found->action, window, bounds);
    }
    static LRESULT CALLBACK Procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            self = static_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if (!self) return DefWindowProcW(hwnd,msg,wp,lp);
        if (msg == kLayout) { self->queued = false; self->Layout(); return 0; }
        if (msg == self->restackMessage) {
            if (!window_layer::Suppressed(hwnd)) self->Layout();
            return 0;
        }
        if (msg == ExplorerCreated()) {
            self->reservation.Reset(); self->QueueLayout(); return 0;
        }
        if (msg == DockAppBar::Notification) {
            if (wp == ABN_POSCHANGED && !self->layingOut) self->QueueLayout();
            return 0;
        }
        switch(msg) {
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:self->Paint();return 0;
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_LBUTTONUP:self->Click({GET_X_LPARAM(lp), GET_Y_LPARAM(lp)});return 0;
        case WM_DISPLAYCHANGE:case WM_DPICHANGED:case WM_SETTINGCHANGE:self->QueueLayout();InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_NCDESTROY:SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);break;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
};
StatusBar::StatusBar(HINSTANCE instance, Activate activate):impl_(std::make_unique<Impl>(instance,std::move(activate))) {}
StatusBar::~StatusBar() = default;
bool StatusBar::Configure(const DisplayMonitor& display, bool reserve) { return impl_->Configure(display,reserve); }
void StatusBar::Update(const control_center::State& state,const std::wstring& input){impl_->Update(state,input);}
void StatusBar::Stop(){impl_->Stop();}
void StatusBar::SetEnglish(bool value){english=value;}
HWND StatusBar::Handle() const{return impl_->window;}
}

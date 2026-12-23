#pragma once
#include <cwchar>
#include <initializer_list>
#include <string>
#include <string_view>

namespace lume::platform::windows {
inline constexpr const wchar_t* ThisPcLocation = L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}";
inline constexpr const wchar_t* RecycleBinLocation = L"::{645FF040-5081-101B-9F08-00AA002F954E}";
inline constexpr const wchar_t* ControlPanelLocation = L"::{26EE0668-A00A-44D7-9371-BEB064C98683}";
inline constexpr const wchar_t* NetworkLocation = L"::{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}";

inline const wchar_t* DockShellLocation(std::wstring_view path) {
    for (const auto* location : {ThisPcLocation, RecycleBinLocation, ControlPanelLocation, NetworkLocation}) {
        const std::wstring_view key(location);
        if (path.size() == key.size() && _wcsnicmp(path.data(), key.data(), key.size()) == 0) return location;
    }
    constexpr std::wstring_view classicControlPanel = L"::{21EC2020-3AEA-1069-A2DD-08002B30309D}";
    const std::wstring_view panel(ControlPanelLocation);
    if (path.size() == classicControlPanel.size() && _wcsnicmp(path.data(), classicControlPanel.data(), path.size()) == 0)
        return ControlPanelLocation;
    if (path.size() > panel.size() && path[panel.size()] == L'\\' &&
        _wcsnicmp(path.data(), panel.data(), panel.size()) == 0) return ControlPanelLocation;
    return nullptr;
}

inline constexpr std::wstring_view AppsFolderPrefix = LR"(shell:AppsFolder\)";

// A single registered application child, never a general Shell parsing path.
inline bool IsAppsFolderItem(std::wstring_view path) {
    if (path.substr(0, AppsFolderPrefix.size()) != AppsFolderPrefix) return false;
    const auto id = path.substr(AppsFolderPrefix.size());
    if (id.empty() || id.size() > 128) return false;
    for (const auto ch : id)
        if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
              (ch >= L'0' && ch <= L'9') || ch == L'.' || ch == L'_' || ch == L'-' || ch == L'!'))
            return false;
    return id != L"." && id != L"..";
}
inline std::wstring AppsFolderItem(std::wstring_view appId) {
    auto path = std::wstring(AppsFolderPrefix) + std::wstring(appId);
    return IsAppsFolderItem(path) ? path : std::wstring{};
}

inline bool IsDockShellTarget(std::wstring_view path) {
    const auto* location = DockShellLocation(path);
    return location && path == location;
}
}

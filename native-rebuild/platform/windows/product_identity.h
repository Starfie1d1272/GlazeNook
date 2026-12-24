#pragma once

namespace lume::platform::windows::product {
inline constexpr wchar_t Name[] = L"Glimm";
// Keep profile paths and Run/StartupApproved entries shared with existing installations.
inline constexpr wchar_t StableName[] = L"GlazeNook";
inline constexpr wchar_t DataKey[] = L"Software\\GlazeNook";
inline constexpr wchar_t ShellMutex[] = L"Local\\GlazeNook.Shell.v1";
inline constexpr wchar_t AppUserModelId[] = L"Starfie1d.GlazeNook";
inline constexpr wchar_t UpstreamShellMutex[] = L"Local\\LumeNativeShell1021";
}

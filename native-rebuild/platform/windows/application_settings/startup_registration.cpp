#include "platform/windows/application_settings/application_settings_ports.h"
#include "platform/windows/application_settings/startup_task.h"
#include "platform/windows/product_identity.h"
#include <windows.h>
#include <utility>

namespace lume::platform::windows {
namespace {
using namespace application_settings;
constexpr wchar_t RunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto& RunValue = product::StableName;
constexpr DWORD MaxBytes = 65536;
constexpr wchar_t ApprovedKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
struct RegistryKey {
    HKEY value = nullptr;
    ~RegistryKey() { if (value) RegCloseKey(value); }
};
class StartupRegistration final : public IStartupRegistration {
public:
    StartupRegistration(bool verification, RetireLegacyTask retire)
        : verification_(verification), executable_(verification ? L"" : ApplicationSettingsExecutablePath()),
          retire_(std::move(retire)) {}
    bool Read(StartupEntry& entry) override {
        entry = {};
        if (verification_) return true;
        RegistryKey key;
        const auto opened = RegOpenKeyExW(HKEY_CURRENT_USER, RunKey, 0,
                                          KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key.value);
        if (opened == ERROR_FILE_NOT_FOUND) { RetireTask(); return true; }
        if (opened != ERROR_SUCCESS) return false;
        if (!ReadValue(key.value, entry) || !ReadApproval(entry)) return false;
        RetireTask();
        return true;
    }
    bool Write(const StartupEntry& entry) override {
        if (verification_ || entry.bytes.size() > MaxBytes || !Owned(entry)) return false;
        RegistryKey key;
        if (!entry.exists) {
            const auto opened = RegOpenKeyExW(HKEY_CURRENT_USER, RunKey, 0,
                                              KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_WOW64_64KEY, &key.value);
            if (opened == ERROR_FILE_NOT_FOUND) { RetireTask(); return true; }
            if (opened != ERROR_SUCCESS) return false;
        } else if (RegCreateKeyExW(HKEY_CURRENT_USER, RunKey, 0, nullptr, REG_OPTION_NON_VOLATILE,
                                  KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr,
                                  &key.value, nullptr) != ERROR_SUCCESS) return false;
        StartupEntry previous;
        // 写入和回滚共用归属检查，不能因服务层先前读到旧值就覆盖后来出现的其他程序。
        if (!ReadValue(key.value, previous) || !ReadApproval(previous) || !Owned(previous)) return false;
        if (SameStartupEntry(previous, entry)) { RetireTask(); return true; }
        if (!entry.exists) {
            const auto deleted = RegDeleteValueW(key.value, RunValue);
            const bool ok = deleted == ERROR_SUCCESS || deleted == ERROR_FILE_NOT_FOUND;
            if (ok) RetireTask();
            return ok;
        }
        const bool ok = RegSetValueExW(key.value, RunValue, 0, entry.type, entry.bytes.data(),
                                       static_cast<DWORD>(entry.bytes.size())) == ERROR_SUCCESS;
        if (!ok) return false;
        // If Windows disabled our entry, enabling the setting explicitly must
        // also enable it in Startup Apps. Preserve the rest of its binary
        // value. Approval belongs only to this application's named Run entry.
        if (previous.disabledByUser != entry.disabledByUser && !WriteApproval(entry.disabledByUser))
            return false;
        if (!previous.exists && !entry.disabledByUser && !WriteApproval(false)) return false;
        RetireTask();
        return true;
    }
private:
    static bool ReadApproval(StartupEntry& entry) {
        if (!entry.exists) return true;
        RegistryKey key;
        const auto opened = RegOpenKeyExW(HKEY_CURRENT_USER, ApprovedKey, 0, KEY_QUERY_VALUE, &key.value);
        if (opened == ERROR_FILE_NOT_FOUND) return true;
        if (opened != ERROR_SUCCESS) return false;
        BYTE bytes[16]{};
        DWORD size = sizeof(bytes), type = 0;
        const auto result = RegQueryValueExW(key.value, RunValue, nullptr, &type, bytes, &size);
        if (result == ERROR_FILE_NOT_FOUND) return true;
        if (result != ERROR_SUCCESS || type != REG_BINARY || size == 0) return false;
        entry.disabledByUser = (bytes[0] & 1) != 0;
        return true;
    }
    static bool WriteApproval(bool disabled) {
        RegistryKey key;
        const auto opened = RegOpenKeyExW(HKEY_CURRENT_USER, ApprovedKey, 0,
                                         KEY_QUERY_VALUE | KEY_SET_VALUE, &key.value);
        if (opened == ERROR_FILE_NOT_FOUND) return !disabled;
        if (opened != ERROR_SUCCESS) return false;
        BYTE bytes[16]{};
        DWORD size = sizeof(bytes), type = 0;
        const auto result = RegQueryValueExW(key.value, RunValue, nullptr, &type, bytes, &size);
        if (result == ERROR_FILE_NOT_FOUND) return !disabled;
        if (result != ERROR_SUCCESS || type != REG_BINARY || size == 0) return false;
        if (((bytes[0] & 1) != 0) == disabled) return true;
        bytes[0] = static_cast<BYTE>((bytes[0] & ~1) | (disabled ? 1 : 0));
        return RegSetValueExW(key.value, RunValue, 0, REG_BINARY, bytes, size) == ERROR_SUCCESS;
    }
    // Single native Run entry; old versions also created a logon task.
    // Retire that duplicate once per process, retrying only on failure.
    void RetireTask() {
        if (!retired_ && retire_) retired_ = retire_();
    }
    bool Owned(const StartupEntry& entry) const {
        if (!StartupCommand(executable_)) return false;
        const auto kind = ClassifyStartupEntry(entry, executable_);
        return kind == StartupEntryKind::Missing || kind == StartupEntryKind::Current || kind == StartupEntryKind::Legacy;
    }
    static bool ReadValue(HKEY key, StartupEntry& entry) {
        entry = {};
        DWORD type = 0, size = 0;
        const auto queried = RegQueryValueExW(key, RunValue, nullptr, &type, nullptr, &size);
        if (queried == ERROR_FILE_NOT_FOUND) return true;
        if (queried != ERROR_SUCCESS || size > MaxBytes) return false;
        StartupEntry result{true, type, std::vector<std::uint8_t>(size)};
        if (RegQueryValueExW(key, RunValue, nullptr, &type, result.bytes.data(), &size) != ERROR_SUCCESS ||
            size > result.bytes.size()) return false;
        result.type = type;
        result.bytes.resize(size);
        entry = std::move(result);
        return true;
    }
    bool verification_ = false;
    std::wstring executable_;
    RetireLegacyTask retire_;
    bool retired_ = false;
};
}
std::shared_ptr<application_settings::IStartupRegistration> CreateApplicationStartupRegistration(
    bool verification, RetireLegacyTask retire) {
    return std::make_shared<StartupRegistration>(verification, std::move(retire));
}
std::wstring ApplicationSettingsExecutablePath() {
    for (DWORD size = 512; size <= 32768; size *= 2) {
        std::wstring path(size, L'\0');
        const auto copied = GetModuleFileNameW(nullptr, path.data(), size);
        if (!copied) return {};
        if (copied < size) { path.resize(copied); return path; }
    }
    return {};
}
}

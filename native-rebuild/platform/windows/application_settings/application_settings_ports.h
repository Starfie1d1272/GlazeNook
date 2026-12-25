#pragma once
#include "core/application_settings/application_settings.h"
#include <functional>
#include <memory>
#include <string>

namespace lume::platform::windows {
std::shared_ptr<application_settings::IPreferencesFile> CreateApplicationSettingsFile(std::string path);
// Tests can inject a no-op retirement instead of accessing Task Scheduler.
using RetireLegacyTask = std::function<bool()>;
std::shared_ptr<application_settings::IStartupRegistration> CreateApplicationStartupRegistration(
    bool verification, RetireLegacyTask retire = {});
std::shared_ptr<application_settings::IUpdateTransport> CreateApplicationUpdateTransport(bool verification);
std::shared_ptr<application_settings::IUpdateInstaller> CreateApplicationUpdateInstaller(bool verification);
bool VerifyApplicationUpdateFile(const std::wstring& path, const application_settings::ManifestResult& release);
std::wstring ApplicationSettingsExecutablePath();
}

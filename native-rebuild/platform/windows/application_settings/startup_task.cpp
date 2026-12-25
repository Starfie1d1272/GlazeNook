#include "platform/windows/application_settings/startup_task.h"
#include "platform/windows/product_identity.h"
#include <windows.h>
#include <comdef.h>
#include <taskschd.h>
#include <wrl/client.h>

namespace lume::platform::windows {
namespace {
using Microsoft::WRL::ComPtr;
struct ComScope {
    HRESULT result;
    ComScope() : result(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    ~ComScope() { if (SUCCEEDED(result)) CoUninitialize(); }
    // RPC_E_CHANGED_MODE: the thread already has COM in another apartment.
    bool Usable() const { return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE; }
};
std::wstring UserName() {
    wchar_t name[257]{};
    DWORD size = 257;
    return GetUserNameW(name, &size) ? std::wstring(name) : std::wstring{};
}
bool Connect(ComPtr<ITaskService>& service, ComPtr<ITaskFolder>& root) {
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service))))
        return false;
    if (FAILED(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()))) return false;
    return SUCCEEDED(service->GetFolder(_bstr_t(L"\\"), &root));
}
}

bool RemoveLegacyStartupTask() {
    try {
        const auto user = UserName();
        if (user.empty()) return false;
        const std::wstring name = std::wstring(product::StableName) + L" Startup (" + user + L")";
        ComScope com;
        if (!com.Usable()) return false;
        ComPtr<ITaskService> service;
        ComPtr<ITaskFolder> root;
        if (!Connect(service, root)) return false;
        ComPtr<IRegisteredTask> registered;
        const auto found = root->GetTask(_bstr_t(name.c_str()), &registered);
        if (found == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) return true;
        if (FAILED(found)) return false;
        ComPtr<ITaskDefinition> task;
        ComPtr<IRegistrationInfo> info;
        ComPtr<IActionCollection> actions;
        ComPtr<IAction> action;
        ComPtr<IExecAction> exec;
        LONG count = 0;
        if (FAILED(registered->get_Definition(&task)) ||
            FAILED(task->get_RegistrationInfo(&info)) ||
            FAILED(task->get_Actions(&actions)) ||
            FAILED(actions->get_Count(&count)) || count != 1 ||
            FAILED(actions->get_Item(1, &action)) ||
            FAILED(action.As(&exec))) return false;
        BSTR rawAuthor = nullptr, rawPath = nullptr, rawArguments = nullptr;
        const auto authorResult = info->get_Author(&rawAuthor);
        const auto pathResult = exec->get_Path(&rawPath);
        const auto argumentsResult = exec->get_Arguments(&rawArguments);
        const _bstr_t author(rawAuthor, false), path(rawPath, false), arguments(rawArguments, false);
        if (FAILED(authorResult) || FAILED(pathResult) || FAILED(argumentsResult)) return false;
        const std::wstring executable = path.length() ? static_cast<const wchar_t*>(path) : L"";
        const auto slash = executable.find_last_of(L"\\/");
        if (slash == std::wstring::npos) return true;
        const auto filename = executable.substr(slash + 1);
        // Leave tasks belonging to a different program or user untouched.
        if (!author.length() || (_wcsicmp(author, L"Glimm") && _wcsicmp(author, L"GlazeNook")) ||
            (_wcsicmp(filename.c_str(), L"Glimm.exe") && _wcsicmp(filename.c_str(), L"GlazeNook.exe")) ||
            !arguments.length() || wcscmp(arguments, L"--tray-only")) return true;
        const auto deleted = root->DeleteTask(_bstr_t(name.c_str()), 0);
        return SUCCEEDED(deleted) || deleted == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
    } catch (...) { return false; }
}
}

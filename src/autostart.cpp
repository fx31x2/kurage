#include "autostart.h"

#include <windows.h>

#include <string>

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// タスクマネージャーなどで無効にされると、ここに記録される。
constexpr wchar_t kApprovedKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr wchar_t kValueName[] = L"Kurage";

std::wstring command() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) return {};
        if (length < path.size()) {
            path.resize(length);
            return L"\"" + path + L"\"";
        }
        path.resize(path.size() * 2);
    }
}

std::wstring registeredCommand() {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName, RRF_RT_REG_SZ, nullptr, nullptr,
                     &size) != ERROR_SUCCESS) {
        return {};
    }
    std::wstring value(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName, RRF_RT_REG_SZ, nullptr, value.data(),
                     &size) != ERROR_SUCCESS) {
        return {};
    }
    value.resize(wcslen(value.c_str()));
    return value;
}

bool registerCommand() {
    const std::wstring value = command();
    return !value.empty() &&
           RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kValueName, REG_SZ, value.c_str(),
                           static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) ==
               ERROR_SUCCESS;
}

bool isBlockedByUser() {
    BYTE data[12]{};
    DWORD size = sizeof(data);
    return RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, kValueName, RRF_RT_REG_BINARY, nullptr,
                        data, &size) == ERROR_SUCCESS &&
           (data[0] & 1) != 0;
}

bool deleteValue(const wchar_t* key) {
    const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, key, kValueName);
    return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
}

}  // namespace

namespace autostart {

bool isEnabled() {
    return !registeredCommand().empty() && !isBlockedByUser();
}

bool setEnabled(bool enabled) {
    if (!enabled) return deleteValue(kRunKey);
    return registerCommand() && deleteValue(kApprovedKey);
}

void refresh() {
    const std::wstring registered = registeredCommand();
    if (!registered.empty() && registered != command()) registerCommand();
}

}  // namespace autostart

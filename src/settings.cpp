#include "settings.h"

#include <windows.h>

#include <shlobj.h>

#include <algorithm>
#include <string>

namespace {

constexpr wchar_t kSection[] = L"Kurage";
constexpr wchar_t kJellyfishCount[] = L"JellyfishCount";
constexpr wchar_t kDisplay[] = L"Display";

std::wstring folder() {
    PWSTR path = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) {
        result = std::wstring(path) + L"\\Kurage";
    }
    CoTaskMemFree(path);
    return result;
}

}  // namespace

Settings Settings::load() {
    Settings settings;
    const std::wstring directory = folder();
    if (directory.empty()) return settings;

    const std::wstring file = directory + L"\\settings.ini";
    const int count = static_cast<int>(
        GetPrivateProfileIntW(kSection, kJellyfishCount, settings.jellyfishCount, file.c_str()));
    settings.jellyfishCount = std::clamp(count, kMinJellyfish, kMaxJellyfish);

    wchar_t display[1024]{};
    GetPrivateProfileStringW(kSection, kDisplay, L"", display, ARRAYSIZE(display), file.c_str());
    settings.display = display;
    return settings;
}

bool Settings::save() const {
    const std::wstring directory = folder();
    if (directory.empty()) return false;
    if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return false;
    }
    const std::wstring file = directory + L"\\settings.ini";
    return WritePrivateProfileStringW(kSection, kJellyfishCount,
                                      std::to_wstring(jellyfishCount).c_str(), file.c_str()) &&
           WritePrivateProfileStringW(kSection, kDisplay, display.c_str(), file.c_str());
}

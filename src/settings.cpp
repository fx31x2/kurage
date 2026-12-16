#include "settings.h"

#include <windows.h>

#include <shlobj.h>

#include <algorithm>
#include <string>

namespace {

constexpr wchar_t kSection[] = L"Kurage";
constexpr wchar_t kJellyfishCount[] = L"JellyfishCount";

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

    const int count = static_cast<int>(
        GetPrivateProfileIntW(kSection, kJellyfishCount, settings.jellyfishCount,
                              (directory + L"\\settings.ini").c_str()));
    settings.jellyfishCount = std::clamp(count, kMinJellyfish, kMaxJellyfish);
    return settings;
}

bool Settings::save() const {
    const std::wstring directory = folder();
    if (directory.empty()) return false;
    if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return false;
    }
    return WritePrivateProfileStringW(kSection, kJellyfishCount,
                                      std::to_wstring(jellyfishCount).c_str(),
                                      (directory + L"\\settings.ini").c_str());
}

#include "display.h"

#include <algorithm>
#include <cstdlib>

namespace {

BOOL CALLBACK addDisplay(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        // \\.\DISPLAY1 などはつなぎ直すと変わるので、仮の名前にしておく。
        reinterpret_cast<std::vector<Display>*>(data)->push_back(
            {info.szDevice, L"", info.rcMonitor, (info.dwFlags & MONITORINFOF_PRIMARY) != 0});
    }
    return TRUE;
}

std::vector<DISPLAYCONFIG_PATH_INFO> activePaths() {
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    LONG result = ERROR_INSUFFICIENT_BUFFER;
    // 数えてから取るまでの間に、つなぎ変えられることがある。
    while (result == ERROR_INSUFFICIENT_BUFFER) {
        UINT32 pathCount = 0;
        UINT32 modeCount = 0;
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) !=
            ERROR_SUCCESS) {
            return {};
        }
        paths.resize(pathCount);
        modes.resize(modeCount);
        result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount,
                                    modes.data(), nullptr);
        paths.resize(pathCount);
    }
    return result == ERROR_SUCCESS ? paths : std::vector<DISPLAYCONFIG_PATH_INFO>{};
}

std::wstring sourceDevice(const DISPLAYCONFIG_PATH_INFO& path) {
    DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
    source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source),
                     path.sourceInfo.adapterId, path.sourceInfo.id};
    if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS) return {};
    return source.viewGdiDeviceName;
}

// 機種の名前と、抜き差ししても変わらない名前を付ける。
void identify(Display& display, const std::vector<DISPLAYCONFIG_PATH_INFO>& paths) {
    std::wstring name;
    for (const DISPLAYCONFIG_PATH_INFO& path : paths) {
        if (sourceDevice(path) != display.id) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target),
                         path.targetInfo.adapterId, path.targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) continue;
        if (target.monitorDevicePath[0]) display.id = target.monitorDevicePath;
        name = target.monitorFriendlyDeviceName;
        // ノートPCの画面は、機種の名前を持たないことが多い。
        const auto technology = target.outputTechnology;
        if (name.empty() && (technology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL ||
                             technology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED ||
                             technology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED)) {
            name = L"内蔵ディスプレイ";
        }
        // 複製して表示しているときは、1台目の名前を使う。
        break;
    }
    display.label = name.empty() ? L"ディスプレイ" : name;
}

// メインから見てどちらにあるかを添える。
const wchar_t* side(const RECT& rect, const RECT& primary) {
    const LONG dx = (rect.left + rect.right) - (primary.left + primary.right);
    const LONG dy = (rect.top + rect.bottom) - (primary.top + primary.bottom);
    if (std::abs(dx) >= std::abs(dy)) return dx < 0 ? L"（左）" : L"（右）";
    return dy < 0 ? L"（上）" : L"（下）";
}

}  // namespace

std::vector<Display> listDisplays() {
    std::vector<Display> displays;
    EnumDisplayMonitors(nullptr, nullptr, addDisplay, reinterpret_cast<LPARAM>(&displays));

    const std::vector<DISPLAYCONFIG_PATH_INFO> paths = activePaths();
    RECT primary{};
    for (Display& display : displays) {
        identify(display, paths);
        if (display.primary) primary = display.rect;
    }
    for (Display& display : displays) {
        display.label += display.primary ? L"（メイン）" : side(display.rect, primary);
    }
    std::sort(displays.begin(), displays.end(), [](const Display& a, const Display& b) {
        return a.rect.left != b.rect.left ? a.rect.left < b.rect.left : a.rect.top < b.rect.top;
    });
    return displays;
}

Display findDisplay(const std::wstring& id) {
    const std::vector<Display> displays = listDisplays();
    const auto found = std::find_if(displays.begin(), displays.end(), [&id](const Display& d) {
        return !id.empty() && d.id == id;
    });
    if (found != displays.end()) return *found;
    const auto primary =
        std::find_if(displays.begin(), displays.end(), [](const Display& d) { return d.primary; });
    if (primary != displays.end()) return *primary;
    return {L"", L"", {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}, true};
}

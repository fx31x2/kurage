#include "tray_icon.h"

#include <commctrl.h>
#include <shellapi.h>

#include "resource.h"

namespace {

constexpr UINT kIconId = 1;

NOTIFYICONDATAW makeData(HWND owner) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = owner;
    data.uID = kIconId;
    return data;
}

}  // namespace

TrayIcon::TrayIcon(HWND owner, UINT callbackMessage)
    : owner_(owner), callbackMessage_(callbackMessage) {}

TrayIcon::~TrayIcon() {
    remove();
}

bool TrayIcon::add() {
    NOTIFYICONDATAW data = makeData(owner_);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = callbackMessage_;
    LoadIconMetric(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_KURAGE), LIM_SMALL, &data.hIcon);
    lstrcpynW(data.szTip, L"Kurage", ARRAYSIZE(data.szTip));
    const bool added = Shell_NotifyIconW(NIM_ADD, &data);
    // 渡したアイコンは複製されるので、もう要らない。
    if (data.hIcon) DestroyIcon(data.hIcon);
    if (!added) return false;

    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    return true;
}

void TrayIcon::remove() {
    NOTIFYICONDATAW data = makeData(owner_);
    Shell_NotifyIconW(NIM_DELETE, &data);
}

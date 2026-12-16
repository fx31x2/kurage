#include "tray_icon.h"

#include <shellapi.h>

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
    data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    lstrcpynW(data.szTip, L"Kurage", ARRAYSIZE(data.szTip));
    if (!Shell_NotifyIconW(NIM_ADD, &data)) return false;

    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    return true;
}

void TrayIcon::remove() {
    NOTIFYICONDATAW data = makeData(owner_);
    Shell_NotifyIconW(NIM_DELETE, &data);
}

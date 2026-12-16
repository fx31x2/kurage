#pragma once

#include <windows.h>

// タスクトレイのアイコン。破棄すると消える。
class TrayIcon {
public:
    // アイコンの操作は callbackMessage として owner に届く。
    TrayIcon(HWND owner, UINT callbackMessage);
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool add();
    void remove();

private:
    HWND owner_;
    UINT callbackMessage_;
};

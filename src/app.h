#pragma once

#include <windows.h>

#include <chrono>
#include <optional>

#include "click_target.h"
#include "jellyfish_menu.h"
#include "overlay.h"
#include "settings.h"
#include "settings_window.h"
#include "tray_icon.h"
#include "world.h"

// アプリ全体。ウィンドウとクラゲをつなぎ、終了まで動かす。
class App {
public:
    App() = default;
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    int run(HINSTANCE instance);

private:
    using Clock = std::chrono::steady_clock;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    // すでに起動していたら、そちらの設定画面を開いて true を返す。
    bool activateRunningInstance();
    bool create(HINSTANCE instance);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void drawFrame();
    void placeClickTarget();
    void toggleJellyfishMenu();
    void loadSettings();
    void applySettings();
    void showTrayMenu(int x, int y);

    HWND hwnd_ = nullptr;
    UINT taskbarCreated_ = 0;
    Clock::time_point lastFrame_;
    Settings settings_;
    Overlay overlay_;
    ClickTarget clickTarget_;
    size_t targetIndex_ = 0;
    JellyfishMenu menu_;
    size_t menuIndex_ = 0;
    SettingsWindow settingsWindow_;
    std::optional<World> world_;
    std::optional<TrayIcon> tray_;
};

#pragma once

#include <windows.h>

#include <vector>

#include "display.h"
#include "settings.h"

// 設定画面。変えた内容はその場で反映される。
class SettingsWindow {
public:
    SettingsWindow() = default;
    ~SettingsWindow();
    SettingsWindow(const SettingsWindow&) = delete;
    SettingsWindow& operator=(const SettingsWindow&) = delete;

    // 設定が変わると、message を owner に送る。
    bool create(HINSTANCE instance, HWND owner, UINT message);
    void open(const Settings& settings);
    const Settings& settings() const { return settings_; }
    // Tab や Esc などのキー操作を処理したら true を返す。
    bool handleKey(MSG& message);

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void createControls(HINSTANCE instance);
    void layout();
    void showCount();
    void showAutostart();
    void showDisplays();
    SIZE windowSize() const;
    int pixels(int value) const { return MulDiv(value, dpi_, USER_DEFAULT_SCREEN_DPI); }

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    HWND countLabel_ = nullptr;
    HWND countValue_ = nullptr;
    HWND countSlider_ = nullptr;
    HWND displayLabel_ = nullptr;
    HWND displayList_ = nullptr;
    HWND autostartCheck_ = nullptr;
    UINT message_ = 0;
    UINT dpi_ = USER_DEFAULT_SCREEN_DPI;
    HFONT font_ = nullptr;
    Settings settings_;
    std::vector<Display> displays_;
};

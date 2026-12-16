#pragma once

#include <windows.h>

// クラゲの隣に出る、ボタンの並んだ小さなメニュー。
class JellyfishMenu {
public:
    JellyfishMenu() = default;
    ~JellyfishMenu();
    JellyfishMenu(const JellyfishMenu&) = delete;
    JellyfishMenu& operator=(const JellyfishMenu&) = delete;

    // ボタンが押されると、WM_COMMAND を owner に送る。
    bool create(HINSTANCE instance, HWND owner);
    // beside は隣に出したいものの範囲。画面のピクセルで渡す。
    void open(const RECT& beside);
    void close();
    bool isOpen() const;
    // 他の場所が押されるか、しばらく触られなければ閉じる。毎フレーム呼ぶ。
    void closeIfAbandoned();

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void paint();
    void createFonts();
    void setHovered(int button);
    int buttonAt(int x, int y) const;
    int pixels(int value) const { return MulDiv(value, dpi_, USER_DEFAULT_SCREEN_DPI); }

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    UINT dpi_ = USER_DEFAULT_SCREEN_DPI;
    HFONT textFont_ = nullptr;
    HFONT iconFont_ = nullptr;
    int hovered_ = -1;
    int pressed_ = -1;
    ULONGLONG lastTouched_ = 0;
};

#pragma once

#include <windows.h>

#include <vector>

#include "vec2.h"

// クラゲの傘に重ねる見えないウィンドウ。傘の形の内側だけがクリックを受け取る。
class ClickTarget {
public:
    ClickTarget() = default;
    ~ClickTarget();
    ClickTarget(const ClickTarget&) = delete;
    ClickTarget& operator=(const ClickTarget&) = delete;

    // 押されると message を owner に送る。
    bool create(HINSTANCE instance, HWND owner, UINT message);
    // outline は center からの相対位置。どちらも画面のピクセルで渡す。
    void place(Vec2 center, const std::vector<Vec2>& outline);
    void hide();
    const RECT& rect() const { return rect_; }

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    UINT message_ = 0;
    RECT rect_{};
    std::vector<POINT> shape_;
};

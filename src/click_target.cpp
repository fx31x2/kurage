#include "click_target.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr wchar_t kWindowClass[] = L"KurageClickTarget";

bool sameShape(const std::vector<POINT>& a, const std::vector<POINT>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](POINT p, POINT q) { return p.x == q.x && p.y == q.y; });
}

}  // namespace

ClickTarget::~ClickTarget() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool ClickTarget::create(HINSTANCE instance, HWND owner, UINT message) {
    owner_ = owner;
    message_ = message;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return false;

    constexpr DWORD exStyle =
        WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    hwnd_ = CreateWindowExW(exStyle, kWindowClass, L"Kurage", WS_POPUP, 0, 0, 0, 0, nullptr,
                            nullptr, instance, this);
    // 完全に透明にすると、クリックも通り抜けてしまう。
    return hwnd_ && SetLayeredWindowAttributes(hwnd_, 0, 1, LWA_ALPHA);
}

void ClickTarget::place(Vec2 center, const std::vector<Vec2>& outline) {
    if (outline.empty()) return;

    std::vector<POINT> shape;
    shape.reserve(outline.size());
    for (const Vec2 point : outline) {
        shape.push_back({std::lround(point.x), std::lround(point.y)});
    }
    const auto [left, right] = std::minmax_element(
        shape.begin(), shape.end(), [](POINT a, POINT b) { return a.x < b.x; });
    const auto [top, bottom] = std::minmax_element(
        shape.begin(), shape.end(), [](POINT a, POINT b) { return a.y < b.y; });
    const LONG offsetX = left->x;
    const LONG offsetY = top->y;
    RECT rect{std::lround(center.x) + offsetX, std::lround(center.y) + offsetY, 0, 0};
    rect.right = rect.left + (right->x - offsetX);
    rect.bottom = rect.top + (bottom->y - offsetY);
    for (POINT& point : shape) {
        point.x -= offsetX;
        point.y -= offsetY;
    }

    if (!EqualRect(&rect, &rect_)) {
        SetWindowPos(hwnd_, nullptr, rect.left, rect.top, rect.right - rect.left,
                     rect.bottom - rect.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
        rect_ = rect;
    }
    if (!sameShape(shape, shape_)) {
        HRGN region = CreatePolygonRgn(shape.data(), static_cast<int>(shape.size()), WINDING);
        // 成功すると、region の後始末は Windows が行う。
        if (region && !SetWindowRgn(hwnd_, region, FALSE)) DeleteObject(region);
        shape_ = std::move(shape);
    }
}

void ClickTarget::hide() {
    if (IsRectEmpty(&rect_)) return;
    ShowWindow(hwnd_, SW_HIDE);
    rect_ = {};
}

LRESULT CALLBACK ClickTarget::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* params = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(params->lpCreateParams));
    }
    auto* self = reinterpret_cast<ClickTarget*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (message) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
        if (self) PostMessageW(self->owner_, self->message_, 0, 0);
        return 0;
    case WM_NCDESTROY:
        if (self) self->hwnd_ = nullptr;
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

#include "jellyfish_menu.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>

#include "commands.h"

namespace {

constexpr wchar_t kWindowClass[] = L"KurageJellyfishMenu";
constexpr ULONGLONG kCloseAfterMilliseconds = 5000;

constexpr int kButtonWidth = 84;
constexpr int kButtonHeight = 36;
constexpr int kPadding = 4;
constexpr int kGap = 12;

constexpr COLORREF kBackground = RGB(24, 29, 38);
constexpr COLORREF kHighlight = RGB(48, 57, 73);
constexpr COLORREF kText = RGB(232, 238, 245);

struct Button {
    Command command;
    const wchar_t* icon;  // Segoe MDL2 Assets の文字。
    const wchar_t* label;
};

constexpr Button kButtons[] = {
    {kCommandSettings, L"\xE713", L"設定"},
    {kCommandQuit, L"\xE7E8", L"終了"},
};
constexpr int kButtonCount = ARRAYSIZE(kButtons);

HFONT createFont(int height, int weight, const wchar_t* name) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, name);
}

bool isOwnWindowAt(POINT point) {
    DWORD process = 0;
    GetWindowThreadProcessId(WindowFromPoint(point), &process);
    return process == GetCurrentProcessId();
}

// 前回呼んでから、マウスのボタンが押されたか。
bool mousePressed() {
    const SHORT left = GetAsyncKeyState(VK_LBUTTON);
    const SHORT right = GetAsyncKeyState(VK_RBUTTON);
    return ((left | right) & 0x8001) != 0;
}

}  // namespace

JellyfishMenu::~JellyfishMenu() {
    if (hwnd_) DestroyWindow(hwnd_);
    if (textFont_) DeleteObject(textFont_);
    if (iconFont_) DeleteObject(iconFont_);
}

bool JellyfishMenu::create(HINSTANCE instance, HWND owner) {
    owner_ = owner;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, kWindowClass,
                            L"Kurage", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, this);
    if (!hwnd_) return false;

    // Windows 10 では失敗し、角は四角いままになる。
    const DWM_WINDOW_CORNER_PREFERENCE corner = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    return true;
}

void JellyfishMenu::open(const RECT& beside) {
    dpi_ = GetDpiForWindow(hwnd_);
    createFonts();
    hovered_ = -1;
    pressed_ = -1;

    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromRect(&beside, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const RECT& work = monitor.rcWork;
    const int width = pixels(kButtonWidth * kButtonCount + kPadding * 2);
    const int height = pixels(kButtonHeight + kPadding * 2);

    // 右に入りきらなければ左に出す。
    int x = beside.right + pixels(kGap);
    if (x + width > work.right) x = beside.left - pixels(kGap) - width;
    const int y = (beside.top + beside.bottom - height) / 2;
    x = std::clamp<int>(x, work.left, work.right - width);
    const int clampedY = std::clamp<int>(y, work.top, work.bottom - height);

    SetWindowPos(hwnd_, HWND_TOPMOST, x, clampedY, width, height,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, FALSE);
    mousePressed();
    lastTouched_ = GetTickCount64();
}

void JellyfishMenu::close() {
    ShowWindow(hwnd_, SW_HIDE);
}

bool JellyfishMenu::isOpen() const {
    return IsWindowVisible(hwnd_);
}

void JellyfishMenu::closeIfAbandoned() {
    if (!isOpen()) return;
    const ULONGLONG now = GetTickCount64();
    if (hovered_ >= 0) lastTouched_ = now;

    POINT cursor{};
    GetCursorPos(&cursor);
    const bool pressedElsewhere = mousePressed() && !isOwnWindowAt(cursor);
    if (pressedElsewhere || now - lastTouched_ > kCloseAfterMilliseconds) close();
}

void JellyfishMenu::createFonts() {
    if (textFont_) DeleteObject(textFont_);
    if (iconFont_) DeleteObject(iconFont_);
    textFont_ = createFont(pixels(14), FW_NORMAL, L"Yu Gothic UI");
    iconFont_ = createFont(pixels(14), FW_NORMAL, L"Segoe MDL2 Assets");
}

int JellyfishMenu::buttonAt(int x, int y) const {
    const int padding = pixels(kPadding);
    if (x < padding || y < padding || y >= padding + pixels(kButtonHeight)) return -1;
    const int button = (x - padding) / pixels(kButtonWidth);
    return button < kButtonCount ? button : -1;
}

void JellyfishMenu::setHovered(int button) {
    if (hovered_ == button) return;
    hovered_ = button;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void JellyfishMenu::paint() {
    PAINTSTRUCT ps;
    HDC screen = BeginPaint(hwnd_, &ps);
    RECT client;
    GetClientRect(hwnd_, &client);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);

    SetDCBrushColor(dc, kBackground);
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, kText);
    HGDIOBJ oldFont = SelectObject(dc, textFont_);
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(DC_BRUSH));

    for (int i = 0; i < kButtonCount; ++i) {
        const int left = pixels(kPadding) + i * pixels(kButtonWidth);
        const int top = pixels(kPadding);
        RECT rect{left, top, left + pixels(kButtonWidth), top + pixels(kButtonHeight)};
        if (i == hovered_) {
            SetDCBrushColor(dc, kHighlight);
            RoundRect(dc, rect.left, rect.top, rect.right + 1, rect.bottom + 1, pixels(8),
                      pixels(8));
        }
        constexpr UINT format = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX;
        rect.left += pixels(14);
        SelectObject(dc, iconFont_);
        DrawTextW(dc, kButtons[i].icon, -1, &rect, format);
        rect.left += pixels(24);
        SelectObject(dc, textFont_);
        DrawTextW(dc, kButtons[i].label, -1, &rect, format);
    }
    BitBlt(screen, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);

    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(hwnd_, &ps);
}

LRESULT JellyfishMenu::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_PAINT:
        paint();
        return 0;
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&track);
        setHovered(buttonAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)));
        return 0;
    }
    case WM_MOUSELEAVE:
        setHovered(-1);
        return 0;
    case WM_LBUTTONDOWN:
        pressed_ = buttonAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_LBUTTONUP: {
        const int button = buttonAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (button >= 0 && button == pressed_) {
            close();
            PostMessageW(owner_, WM_COMMAND, kButtons[button].command, 0);
        }
        pressed_ = -1;
        return 0;
    }
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

LRESULT CALLBACK JellyfishMenu::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* params = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* self = static_cast<JellyfishMenu*>(params->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    auto* self = reinterpret_cast<JellyfishMenu*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->handle(message, wParam, lParam);
}

#include "settings_window.h"

#include <commctrl.h>

#include <string>

#include "autostart.h"
#include "resource.h"

namespace {

constexpr wchar_t kWindowClass[] = L"KurageSettings";
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
constexpr DWORD kExStyle = WS_EX_TOPMOST;

constexpr int kWidth = 320;
constexpr int kHeight = 200;
constexpr int kMargin = 20;

}  // namespace

SettingsWindow::~SettingsWindow() {
    if (hwnd_) DestroyWindow(hwnd_);
    if (font_) DeleteObject(font_);
}

bool SettingsWindow::create(HINSTANCE instance, HWND owner, UINT message) {
    owner_ = owner;
    message_ = message;

    const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_KURAGE));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(kExStyle, kWindowClass, L"Kurageの設定", kStyle, 0, 0, 0, 0, nullptr,
                            nullptr, instance, this);
    if (!hwnd_) return false;
    createControls(instance);
    return countLabel_ && countValue_ && countSlider_ && displayLabel_ && displayList_ &&
           autostartCheck_;
}

void SettingsWindow::createControls(HINSTANCE instance) {
    const auto add = [&](const wchar_t* type, const wchar_t* text, DWORD style) {
        return CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, hwnd_,
                               nullptr, instance, nullptr);
    };
    countLabel_ = add(WC_STATICW, L"クラゲの数", SS_LEFT);
    countValue_ = add(WC_STATICW, L"", SS_RIGHT);
    // 読み上げソフトがラベルを見つけられるよう、スライダーは最後に置く。
    countSlider_ = add(TRACKBAR_CLASSW, L"クラゲの数", WS_TABSTOP | TBS_HORZ | TBS_NOTICKS);
    SendMessageW(countSlider_, TBM_SETRANGE, FALSE,
                 MAKELPARAM(Settings::kMinJellyfish, Settings::kMaxJellyfish));
    SendMessageW(countSlider_, TBM_SETPAGESIZE, 0, 5);
    displayLabel_ = add(WC_STATICW, L"表示するディスプレイ", SS_LEFT);
    displayList_ = add(WC_COMBOBOXW, L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
    autostartCheck_ = add(WC_BUTTONW, L"PC起動時に開く", WS_TABSTOP | BS_AUTOCHECKBOX);
}

void SettingsWindow::open(const Settings& settings) {
    settings_ = settings;
    SendMessageW(countSlider_, TBM_SETPOS, TRUE, settings_.jellyfishCount);
    showCount();
    showDisplays();
    showAutostart();

    // 開いているときは動かさず、前に出すだけにする。
    if (!IsWindowVisible(hwnd_)) {
        dpi_ = GetDpiForWindow(hwnd_);
        const SIZE size = windowSize();
        RECT work;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        SetWindowPos(hwnd_, HWND_TOPMOST, (work.left + work.right - size.cx) / 2,
                     (work.top + work.bottom - size.cy) / 2, size.cx, size.cy, SWP_NOACTIVATE);
        layout();
        ShowWindow(hwnd_, SW_SHOW);
    }
    SetForegroundWindow(hwnd_);
    SetFocus(countSlider_);
}

bool SettingsWindow::handleKey(MSG& message) {
    return IsWindowVisible(hwnd_) && IsDialogMessageW(hwnd_, &message);
}

SIZE SettingsWindow::windowSize() const {
    RECT rect{0, 0, pixels(kWidth), pixels(kHeight)};
    AdjustWindowRectExForDpi(&rect, kStyle, FALSE, kExStyle, dpi_);
    return {rect.right - rect.left, rect.bottom - rect.top};
}

void SettingsWindow::layout() {
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi_);
    const HFONT font = CreateFontIndirectW(&metrics.lfMessageFont);
    for (const HWND control :
         {countLabel_, countValue_, countSlider_, displayLabel_, displayList_, autostartCheck_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    if (font_) DeleteObject(font_);
    font_ = font;

    const auto place = [this](HWND control, int x, int y, int width, int height) {
        SetWindowPos(control, nullptr, pixels(x), pixels(y), pixels(width), pixels(height),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    };
    place(countLabel_, kMargin, 20, 160, 20);
    place(countValue_, kWidth - kMargin - 80, 20, 80, 20);
    // スライダーの溝は内側に描かれるので、その分だけ広げて端を揃える。
    place(countSlider_, kMargin - 8, 48, kWidth - (kMargin - 8) * 2, 32);
    place(displayLabel_, kMargin, 92, kWidth - kMargin * 2, 20);
    // 高さには、開いたときの一覧の分も含める。
    place(displayList_, kMargin, 116, kWidth - kMargin * 2, 200);
    place(autostartCheck_, kMargin, 156, kWidth - kMargin * 2, 24);
}

void SettingsWindow::showCount() {
    const std::wstring text = std::to_wstring(settings_.jellyfishCount) + L"匹";
    SetWindowTextW(countValue_, text.c_str());
}

void SettingsWindow::showDisplays() {
    displays_ = listDisplays();
    SendMessageW(displayList_, CB_RESETCONTENT, 0, 0);
    int selected = -1;
    for (size_t i = 0; i < displays_.size(); ++i) {
        SendMessageW(displayList_, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(displays_[i].label.c_str()));
        if (displays_[i].id == settings_.display) selected = static_cast<int>(i);
    }
    // 選んでいたディスプレイが外れているときは、いま映しているメインを選んでおく。
    if (selected < 0) {
        const std::wstring current = findDisplay(settings_.display).id;
        for (size_t i = 0; i < displays_.size(); ++i) {
            if (displays_[i].id == current) selected = static_cast<int>(i);
        }
    }
    SendMessageW(displayList_, CB_SETCURSEL, selected, 0);
}

void SettingsWindow::showAutostart() {
    SendMessageW(autostartCheck_, BM_SETCHECK, autostart::isEnabled() ? BST_CHECKED : BST_UNCHECKED,
                 0);
}

LRESULT SettingsWindow::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_HSCROLL: {
        const int count = static_cast<int>(SendMessageW(countSlider_, TBM_GETPOS, 0, 0));
        if (count != settings_.jellyfishCount) {
            settings_.jellyfishCount = count;
            showCount();
            SendMessageW(owner_, message_, 0, 0);
        }
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wParam);
        const auto* rect = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd_, nullptr, rect->left, rect->top, rect->right - rect->left,
                     rect->bottom - rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        return 0;
    }
    case WM_DISPLAYCHANGE:
        showDisplays();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL) ShowWindow(hwnd_, SW_HIDE);
        if (reinterpret_cast<HWND>(lParam) == displayList_ && HIWORD(wParam) == CBN_SELCHANGE) {
            const LRESULT index = SendMessageW(displayList_, CB_GETCURSEL, 0, 0);
            if (index >= 0 && static_cast<size_t>(index) < displays_.size() &&
                displays_[index].id != settings_.display) {
                settings_.display = displays_[index].id;
                SendMessageW(owner_, message_, 0, 0);
            }
        }
        if (reinterpret_cast<HWND>(lParam) == autostartCheck_ && HIWORD(wParam) == BN_CLICKED) {
            autostart::setEnabled(SendMessageW(autostartCheck_, BM_GETCHECK, 0, 0) == BST_CHECKED);
            // 登録できなかったときは、チェックも元に戻す。
            showAutostart();
        }
        return 0;
    case WM_CLOSE:
        ShowWindow(hwnd_, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

LRESULT CALLBACK SettingsWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam,
                                            LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* params = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* self = static_cast<SettingsWindow*>(params->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    auto* self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->handle(message, wParam, lParam);
}

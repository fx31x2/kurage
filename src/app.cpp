#include "app.h"

#include <windowsx.h>

#include <cmath>
#include <vector>

#include "autostart.h"
#include "commands.h"

namespace {

constexpr wchar_t kWindowClass[] = L"KurageMain";
constexpr wchar_t kMutexName[] = L"Local\\KurageRunning";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kJellyfishMessage = WM_APP + 2;
constexpr UINT kSettingsMessage = WM_APP + 3;
constexpr UINT_PTR kFrameTimer = 1;
constexpr UINT kFrameMilliseconds = 30;
// カーソルがこの距離まで近づいたクラゲを、押せるようにする。
constexpr float kReach = 150;

}  // namespace

int App::run(HINSTANCE instance) {
    if (activateRunningInstance()) return 0;
    if (!create(instance)) {
        MessageBoxW(nullptr, L"画面の準備に失敗しました。", L"Kurage", MB_ICONERROR);
        return 1;
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (settingsWindow_.handleKey(msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

bool App::activateRunningInstance() {
    // 終了するまで持ち続けるので、閉じるのは Windows に任せる。
    CreateMutexW(nullptr, FALSE, kMutexName);
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;

    if (const HWND running = FindWindowW(kWindowClass, nullptr)) {
        DWORD process = 0;
        GetWindowThreadProcessId(running, &process);
        AllowSetForegroundWindow(process);
        PostMessageW(running, WM_COMMAND, kCommandSettings, 0);
    }
    return true;
}

bool App::create(HINSTANCE instance) {
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return false;

    hwnd_ = CreateWindowExW(0, kWindowClass, L"Kurage", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                            instance, this);
    settings_ = Settings::load();
    if (!hwnd_ || !overlay_.create(instance, settings_.display) ||
        !clickTarget_.create(instance, hwnd_, kJellyfishMessage) ||
        !menu_.create(instance, hwnd_) ||
        !settingsWindow_.create(instance, hwnd_, kSettingsMessage)) {
        return false;
    }

    tray_.emplace(hwnd_, kTrayMessage);
    // タスクバーの準備前なら失敗するが、TaskbarCreated が届いたときに置き直す。
    tray_->add();

    autostart::refresh();
    world_.emplace(overlay_.size(), settings_.jellyfishCount);
    lastFrame_ = Clock::now();
    return SetTimer(hwnd_, kFrameTimer, kFrameMilliseconds, nullptr) != 0;
}

void App::drawFrame() {
    const Clock::time_point now = Clock::now();
    world_->resize(overlay_.size());
    world_->advance(std::chrono::duration<double>(now - lastFrame_).count());
    lastFrame_ = now;

    overlay_.beginFrame();
    world_->draw(overlay_.lines());
    if (!overlay_.endFrame()) overlay_.recover();

    placeClickTarget();
    menu_.closeIfAbandoned();
}

// ウィンドウを動かすのは重いので、カーソルの近くにいる1匹だけを押せるようにする。
void App::placeClickTarget() {
    const float scale = overlay_.scale();
    const POINT origin = overlay_.origin();
    POINT cursor{};
    GetCursorPos(&cursor);
    cursor.x -= origin.x;
    cursor.y -= origin.y;

    const std::vector<Jellyfish>& jellyfish = world_->jellyfish();
    float nearest = kReach;
    const Jellyfish* target = nullptr;
    for (size_t i = 0; i < jellyfish.size(); ++i) {
        const Vec2 position = jellyfish[i].position();
        const float distance =
            std::hypot(position.x - cursor.x / scale, position.y - cursor.y / scale);
        if (distance < nearest) {
            nearest = distance;
            target = &jellyfish[i];
            targetIndex_ = i;
        }
    }
    if (!target) {
        clickTarget_.hide();
        return;
    }

    std::vector<Vec2> outline = target->bellOutline();
    for (Vec2& point : outline) point = {point.x * scale, point.y * scale};
    const Vec2 position = target->position();
    clickTarget_.place({position.x * scale + origin.x, position.y * scale + origin.y}, outline);
}

void App::toggleJellyfishMenu() {
    if (menu_.isOpen() && menuIndex_ == targetIndex_) {
        menu_.close();
        return;
    }
    menuIndex_ = targetIndex_;
    menu_.open(clickTarget_.rect());
}

void App::applySettings() {
    const bool moved = settingsWindow_.settings().display != settings_.display;
    settings_ = settingsWindow_.settings();
    world_->setCount(settings_.jellyfishCount);
    if (moved) {
        // 前のディスプレイにメニューを残さない。
        menu_.close();
        if (!overlay_.showOn(settings_.display)) overlay_.recover();
    }
    settings_.save();
}

void App::showTrayMenu(int x, int y) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kCommandQuit, L"終了");
    // 前面にしておかないと、メニューの外を押しても閉じない。
    SetForegroundWindow(hwnd_);
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, x, y, hwnd_, nullptr);
    DestroyMenu(menu);
}

LRESULT App::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    // エクスプローラーが再起動するとアイコンが消えるので、置き直す。
    if (taskbarCreated_ && message == taskbarCreated_) {
        if (tray_) tray_->add();
        return 0;
    }

    switch (message) {
    case WM_TIMER:
        if (wParam == kFrameTimer) drawFrame();
        return 0;
    case kTrayMessage:
        if (LOWORD(lParam) == WM_CONTEXTMENU) {
            showTrayMenu(GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam));
        }
        return 0;
    case kJellyfishMessage:
        toggleJellyfishMenu();
        return 0;
    case kSettingsMessage:
        applySettings();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == kCommandQuit) DestroyWindow(hwnd_);
        if (LOWORD(wParam) == kCommandSettings) settingsWindow_.open(settings_);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd_, kFrameTimer);
        if (tray_) tray_->remove();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

LRESULT CALLBACK App::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* params = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        auto* self = static_cast<App*>(params->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    auto* self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return self ? self->handle(message, wParam, lParam)
                : DefWindowProcW(hwnd, message, wParam, lParam);
}

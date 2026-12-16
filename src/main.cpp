#include <windows.h>
#include <windowsx.h>

#include <chrono>
#include <vector>

#include "click_target.h"
#include "commands.h"
#include "jellyfish_menu.h"
#include "overlay.h"
#include "tray_icon.h"
#include "world.h"

namespace {

constexpr wchar_t kWindowClass[] = L"KurageMain";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kJellyfishMessage = WM_APP + 2;
constexpr UINT_PTR kFrameTimer = 1;
constexpr UINT kFrameMilliseconds = 30;

using Clock = std::chrono::steady_clock;

Overlay* g_overlay = nullptr;
World* g_world = nullptr;
ClickTarget* g_clickTarget = nullptr;
JellyfishMenu* g_menu = nullptr;
TrayIcon* g_tray = nullptr;
Clock::time_point g_lastFrame;
UINT g_taskbarCreated = 0;

Vec2 toPixels(Vec2 point) {
    const float scale = g_overlay->scale();
    return {point.x * scale, point.y * scale};
}

void placeClickTarget() {
    const Jellyfish& jellyfish = g_world->jellyfish().front();
    std::vector<Vec2> outline = jellyfish.bellOutline();
    for (Vec2& point : outline) point = toPixels(point);
    g_clickTarget->place(toPixels(jellyfish.position()), outline);
}

void toggleJellyfishMenu() {
    if (g_menu->isOpen()) {
        g_menu->close();
    } else {
        g_menu->open(g_clickTarget->rect());
    }
}

void drawFrame() {
    const Clock::time_point now = Clock::now();
    g_world->resize(g_overlay->size());
    g_world->advance(std::chrono::duration<double>(now - g_lastFrame).count());
    g_lastFrame = now;

    g_overlay->beginFrame();
    g_world->draw(g_overlay->lines());
    if (!g_overlay->endFrame()) g_overlay->recover();

    placeClickTarget();
    g_menu->closeIfAbandoned();
}

void showTrayMenu(HWND hwnd, int x, int y) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kCommandQuit, L"終了");
    // 前面にしておかないと、メニューの外を押しても閉じない。
    SetForegroundWindow(hwnd);
    TrackPopupMenuEx(menu, TPM_RIGHTBUTTON, x, y, hwnd, nullptr);
    DestroyMenu(menu);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    // エクスプローラーが再起動するとアイコンが消えるので、置き直す。
    if (g_taskbarCreated && message == g_taskbarCreated) {
        if (g_tray) g_tray->add();
        return 0;
    }

    switch (message) {
    case WM_TIMER:
        if (wParam == kFrameTimer) drawFrame();
        return 0;
    case kTrayMessage:
        if (LOWORD(lParam) == WM_CONTEXTMENU) {
            showTrayMenu(hwnd, GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam));
        }
        return 0;
    case kJellyfishMessage:
        toggleJellyfishMenu();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == kCommandQuit) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, kFrameTimer);
        if (g_tray) g_tray->remove();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

}  // namespace

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    HWND hwnd = CreateWindowExW(0, kWindowClass, L"Kurage", WS_POPUP, 0, 0, 0, 0,
                                nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 1;

    Overlay overlay;
    ClickTarget clickTarget;
    JellyfishMenu menu;
    if (!overlay.create(instance) || !clickTarget.create(instance, hwnd, kJellyfishMessage) ||
        !menu.create(instance, hwnd)) {
        MessageBoxW(nullptr, L"画面の準備に失敗しました。", L"Kurage", MB_ICONERROR);
        return 1;
    }

    TrayIcon tray(hwnd, kTrayMessage);
    g_tray = &tray;
    // タスクバーの準備前なら失敗するが、TaskbarCreated が届いたときに置き直す。
    tray.add();

    World world(overlay.size());
    g_overlay = &overlay;
    g_world = &world;
    g_clickTarget = &clickTarget;
    g_menu = &menu;
    g_lastFrame = Clock::now();
    if (!SetTimer(hwnd, kFrameTimer, kFrameMilliseconds, nullptr)) return 1;

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_tray = nullptr;
    return static_cast<int>(msg.wParam);
}

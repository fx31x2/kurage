#include <windows.h>
#include <windowsx.h>

#include "overlay.h"
#include "tray_icon.h"

namespace {

constexpr wchar_t kWindowClass[] = L"KurageMain";
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kCommandQuit = 1;

TrayIcon* g_tray = nullptr;
UINT g_taskbarCreated = 0;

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
    case kTrayMessage:
        if (LOWORD(lParam) == WM_CONTEXTMENU) {
            showTrayMenu(hwnd, GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam));
        }
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == kCommandQuit) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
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
    if (!overlay.create(instance)) {
        MessageBoxW(nullptr, L"画面の準備に失敗しました。", L"Kurage", MB_ICONERROR);
        return 1;
    }

    TrayIcon tray(hwnd, kTrayMessage);
    g_tray = &tray;
    // タスクバーの準備前なら失敗するが、TaskbarCreated が届いたときに置き直す。
    tray.add();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_tray = nullptr;
    return static_cast<int>(msg.wParam);
}

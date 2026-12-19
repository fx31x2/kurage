#include "overlay.h"

#include "display.h"

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t kWindowClass[] = L"KurageOverlay";
constexpr UINT kBufferCount = 2;

// 常駐するので、消費電力の少ない GPU を優先する。
ComPtr<IDXGIAdapter1> findLowPowerAdapter() {
    ComPtr<IDXGIFactory6> factory;
    if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) return nullptr;
    ComPtr<IDXGIAdapter1> adapter;
    if (FAILED(factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_MINIMUM_POWER,
                                                   IID_PPV_ARGS(&adapter)))) {
        return nullptr;
    }
    return adapter;
}

float displayScale(HWND hwnd) {
    return static_cast<float>(GetDpiForWindow(hwnd)) / USER_DEFAULT_SCREEN_DPI;
}

}  // namespace

Overlay::~Overlay() {
    if (hwnd_) DestroyWindow(hwnd_);
}

bool Overlay::create(HINSTANCE instance, const std::wstring& display) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return false;

    // LAYERED と TRANSPARENT の両方がないと、他のアプリにクリックが届かない。
    constexpr DWORD exStyle = WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_TRANSPARENT |
                              WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    display_ = display;
    const RECT rect = findDisplay(display_).rect;
    origin_ = {rect.left, rect.top};
    width_ = rect.right - rect.left;
    height_ = rect.bottom - rect.top;
    hwnd_ = CreateWindowExW(exStyle, kWindowClass, L"Kurage", WS_POPUP, origin_.x, origin_.y,
                            width_, height_, nullptr, nullptr, instance, this);
    if (!hwnd_) return false;
    // 全画面アプリと誤認されると、通知が止まりタスクバーも隠れる。
    SetPropW(hwnd_, L"NonRudeHWND", reinterpret_cast<HANDLE>(TRUE));

    scale_ = displayScale(hwnd_);

    if (!createGraphics()) return false;
    beginFrame();
    if (!endFrame()) return false;
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    return true;
}

bool Overlay::createGraphics() {
    if (createDevice() && createSwapChain() && lines_.create(device_.Get()) &&
        afterimage_.create(device_.Get()) &&
        afterimage_.resize(device_.Get(), context_.Get(), width_, height_)) {
        return true;
    }
    releaseGraphics();
    return false;
}

void Overlay::releaseGraphics() {
    visual_.Reset();
    compositionTarget_.Reset();
    composition_.Reset();
    target_.Reset();
    swapChain_.Reset();
    context_.Reset();
    device_.Reset();
}

bool Overlay::recover() {
    releaseGraphics();
    return createGraphics();
}

bool Overlay::createDevice() {
    const ComPtr<IDXGIAdapter1> adapter = findLowPowerAdapter();
    constexpr UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    if (adapter && SUCCEEDED(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                                               flags, nullptr, 0, D3D11_SDK_VERSION, &device_,
                                               nullptr, &context_))) {
        return true;
    }
    return SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
                                       D3D11_SDK_VERSION, &device_, nullptr, &context_));
}

bool Overlay::createSwapChain() {
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory;
    if (FAILED(device_.As(&dxgiDevice)) || FAILED(dxgiDevice->GetAdapter(&adapter)) ||
        FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = width_;
    desc.Height = height_;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = kBufferCount;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (FAILED(factory->CreateSwapChainForComposition(device_.Get(), &desc, nullptr,
                                                      &swapChain_))) {
        return false;
    }

    return SUCCEEDED(DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&composition_))) &&
           SUCCEEDED(composition_->CreateTargetForHwnd(hwnd_, TRUE, &compositionTarget_)) &&
           SUCCEEDED(composition_->CreateVisual(&visual_)) &&
           SUCCEEDED(visual_->SetContent(swapChain_.Get())) &&
           SUCCEEDED(compositionTarget_->SetRoot(visual_.Get())) &&
           SUCCEEDED(composition_->Commit());
}

bool Overlay::showOn(const std::wstring& display) {
    display_ = display;
    return fitToDisplay();
}

bool Overlay::fitToDisplay() {
    const RECT rect = findDisplay(display_).rect;
    origin_ = {rect.left, rect.top};
    width_ = rect.right - rect.left;
    height_ = rect.bottom - rect.top;
    // 拡大率の違うディスプレイへ移ると、動かしている途中に WM_DPICHANGED が届く。
    fitting_ = true;
    SetWindowPos(hwnd_, HWND_TOPMOST, origin_.x, origin_.y, width_, height_, SWP_NOACTIVATE);
    fitting_ = false;
    scale_ = displayScale(hwnd_);

    // バッファへの参照が残っていると、大きさを変えられない。
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    target_.Reset();
    if (FAILED(swapChain_->ResizeBuffers(0, width_, height_, DXGI_FORMAT_UNKNOWN, 0)) ||
        !afterimage_.resize(device_.Get(), context_.Get(), width_, height_)) {
        return false;
    }
    beginFrame();
    return endFrame();
}

void Overlay::beginFrame() {
    lines_.begin(scale_);
}

bool Overlay::endFrame() {
    if (!swapChain_) return false;
    if (!target_) {
        ComPtr<ID3D11Texture2D> buffer;
        if (FAILED(swapChain_->GetBuffer(0, IID_PPV_ARGS(&buffer))) ||
            FAILED(device_->CreateRenderTargetView(buffer.Get(), nullptr, &target_))) {
            return false;
        }
    }
    afterimage_.begin(context_.Get());
    if (!lines_.draw(context_.Get(), static_cast<float>(width_), static_cast<float>(height_))) {
        return false;
    }
    afterimage_.copyTo(context_.Get(), target_.Get());
    return SUCCEEDED(swapChain_->Present(1, 0));
}

LRESULT CALLBACK Overlay::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto* params = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(params->lpCreateParams));
    }
    auto* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (message) {
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        // つないでいたディスプレイが外れたら、メインに移る。
        if (self && self->swapChain_ && !self->fitting_) self->fitToDisplay();
        return 0;
    case WM_NCDESTROY:
        RemovePropW(hwnd, L"NonRudeHWND");
        if (self) self->hwnd_ = nullptr;
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

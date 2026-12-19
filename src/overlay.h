#pragma once

#include <windows.h>

#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <string>

#include "afterimage.h"
#include "line_renderer.h"
#include "vec2.h"

// ディスプレイ1台の全体に重なる透明なウィンドウ。クリックは後ろに通す。
class Overlay {
public:
    Overlay() = default;
    ~Overlay();
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    // display は設定に保存したディスプレイの名前。つながっていなければメインに出す。
    bool create(HINSTANCE instance, const std::wstring& display);
    bool showOn(const std::wstring& display);

    // beginFrame から endFrame までに lines() へ追加した線が画面に出る。
    void beginFrame();
    bool endFrame();
    // GPU がリセットされて描けなくなったときに、最初から作り直す。
    bool recover();
    LineRenderer& lines() { return lines_; }
    // 拡大率をかける前の大きさ。
    Vec2 size() const { return {width_ / scale_, height_ / scale_}; }
    float scale() const { return scale_; }
    // 画面の左上が、デスクトップ全体のどこにあるか。
    POINT origin() const { return origin_; }

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    bool createGraphics();
    void releaseGraphics();
    bool createDevice();
    bool createSwapChain();
    bool fitToDisplay();

    HWND hwnd_ = nullptr;
    std::wstring display_;
    bool fitting_ = false;
    POINT origin_{};
    UINT width_ = 0;
    UINT height_ = 0;
    float scale_ = 1;
    LineRenderer lines_;
    Afterimage afterimage_;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> composition_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
};

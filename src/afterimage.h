#pragma once

#include <d3d11.h>
#include <wrl/client.h>

// 前のフレームを薄めながら描き重ねて、残像を作る画像。
class Afterimage {
public:
    bool create(ID3D11Device* device);
    // 大きさを変えると、それまでの残像は消える。
    bool resize(ID3D11Device* device, ID3D11DeviceContext* context, UINT width, UINT height);

    // 残像を1フレーム分薄め、描画先をこの画像にする。
    void begin(ID3D11DeviceContext* context);
    void copyTo(ID3D11DeviceContext* context, ID3D11RenderTargetView* target);

private:
    void drawFullScreen(ID3D11DeviceContext* context, ID3D11PixelShader* pixelShader);

    D3D11_VIEWPORT viewport_{};
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> target_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> source_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> fadeShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> copyShader_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> fadeBlend_;
};

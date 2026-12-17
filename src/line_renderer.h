#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <vector>

#include "vec2.h"

// 縁をぼかした白い線分をまとめて描く。座標と太さは拡大率をかける前の値で渡す。
class LineRenderer {
public:
    bool create(ID3D11Device* device);

    void begin(float scale);
    // 前に追加した線の終わりから始めると、なめらかにつながる。
    void add(Vec2 a, Vec2 b, float alpha, float lineWidth);
    // 設定済みの描画先に、begin の後に追加した線をすべて描く。
    bool draw(ID3D11DeviceContext* context, float width, float height);

private:
    struct Vertex {
        float x, y;
        float across;
        float halfWidth;
        float alpha;
    };

    bool upload(ID3D11DeviceContext* context);

    float scale_ = 1;
    Vec2 lastEnd_{};
    Vec2 lastDirection_{};
    std::vector<Vertex> vertices_;
    UINT capacity_ = 0;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> viewBuffer_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> blend_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer_;
};

#include "line_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "shader.h"

using Microsoft::WRL::ComPtr;

namespace {

constexpr char kShader[] = R"(
cbuffer View : register(b0) { float2 viewSize; float2 padding; };

struct Input { float2 position : POSITION; float across : ACROSS; float halfWidth : HALFWIDTH; float alpha : ALPHA; };
struct Varying { float4 position : SV_Position; float across : ACROSS; float halfWidth : HALFWIDTH; float alpha : ALPHA; };

Varying vsMain(Input v) {
    Varying o;
    o.position = float4(v.position.x / viewSize.x * 2 - 1, 1 - v.position.y / viewSize.y * 2, 0, 1);
    o.across = v.across;
    o.halfWidth = v.halfWidth;
    o.alpha = v.alpha;
    return o;
}

float4 psMain(Varying v) : SV_Target {
    float a = v.alpha * saturate(v.halfWidth + 0.5 - abs(v.across));
    return float4(a, a, a, a);
}
)";

struct View {
    float width, height;
    float padding[2];
};

}  // namespace

bool LineRenderer::create(ID3D11Device* device) {
    device_ = device;
    vertexBuffer_.Reset();
    capacity_ = 0;
    const ComPtr<ID3DBlob> vs = compileShader(kShader, "vsMain", "vs_4_0");
    const ComPtr<ID3DBlob> ps = compileShader(kShader, "psMain", "ps_4_0");
    if (!vs || !ps) return false;

    constexpr D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"ACROSS", 0, DXGI_FORMAT_R32_FLOAT, 0, offsetof(Vertex, across), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"HALFWIDTH", 0, DXGI_FORMAT_R32_FLOAT, 0, offsetof(Vertex, halfWidth), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"ALPHA", 0, DXGI_FORMAT_R32_FLOAT, 0, offsetof(Vertex, alpha), D3D11_INPUT_PER_VERTEX_DATA, 0},
    };

    D3D11_BUFFER_DESC view{};
    view.ByteWidth = sizeof(View);
    view.Usage = D3D11_USAGE_DEFAULT;
    view.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

    // 色は透明度をかけ済みの値で扱う。
    D3D11_BLEND_DESC blend{};
    auto& target = blend.RenderTarget[0];
    target.BlendEnable = TRUE;
    target.SrcBlend = target.SrcBlendAlpha = D3D11_BLEND_ONE;
    target.DestBlend = target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    D3D11_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D11_FILL_SOLID;
    rasterizer.CullMode = D3D11_CULL_NONE;
    rasterizer.DepthClipEnable = TRUE;

    return SUCCEEDED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(),
                                                nullptr, &vertexShader_)) &&
           SUCCEEDED(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(),
                                               nullptr, &pixelShader_)) &&
           SUCCEEDED(device->CreateInputLayout(layout, ARRAYSIZE(layout), vs->GetBufferPointer(),
                                               vs->GetBufferSize(), &inputLayout_)) &&
           SUCCEEDED(device->CreateBuffer(&view, nullptr, &viewBuffer_)) &&
           SUCCEEDED(device->CreateBlendState(&blend, &blend_)) &&
           SUCCEEDED(device->CreateRasterizerState(&rasterizer, &rasterizer_));
}

void LineRenderer::begin(float scale) {
    scale_ = scale;
    vertices_.clear();
}

void LineRenderer::add(Vec2 a, Vec2 b, float alpha, float lineWidth) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::hypot(dx, dy);
    if (length < 0.0001f) return;
    const float ux = dx / length;
    const float uy = dy / length;

    // 1ピクセルより細い線は、幅を1ピクセルのまま薄くして表す。
    const float pixels = lineWidth * scale_;
    const float halfWidth = std::max(pixels, 1.0f) / 2;
    const float opacity = alpha * std::min(pixels, 1.0f);

    // 縁をぼかす分だけ四角形を広げる。
    const float edge = halfWidth + 1;
    const float nx = -uy * edge;
    const float ny = ux * edge;
    float ax = a.x * scale_;
    float ay = a.y * scale_;
    const float bx = b.x * scale_;
    const float by = b.y * scale_;

    // 重なった継ぎ目は明るい点になるので、前の線と同じ斜めの切り口で合わせる。
    float joinX = nx;
    float joinY = ny;
    if (!vertices_.empty() && a.x == lastEnd_.x && a.y == lastEnd_.y) {
        const float turn = ux * lastDirection_.x + uy * lastDirection_.y;
        if (turn > 0.5f) {
            const float unitX = -(uy + lastDirection_.y) / (1 + turn);
            const float unitY = (ux + lastDirection_.x) / (1 + turn);
            joinX = unitX * edge;
            joinY = unitY * edge;
            Vertex* last = &vertices_.back() - 5;
            const float lastEdge = last[2].across;
            last[2].x = last[3].x = ax + unitX * lastEdge;
            last[2].y = last[3].y = ay + unitY * lastEdge;
            last[5].x = ax - unitX * lastEdge;
            last[5].y = ay - unitY * lastEdge;
        } else {
            // 急に曲がるところは切れ目が空くので、少し重ねる。
            ax -= ux * halfWidth / 2;
            ay -= uy * halfWidth / 2;
        }
    }
    lastEnd_ = b;
    lastDirection_ = {ux, uy};

    const Vertex a0{ax + joinX, ay + joinY, edge, halfWidth, opacity};
    const Vertex a1{ax - joinX, ay - joinY, -edge, halfWidth, opacity};
    const Vertex b0{bx + nx, by + ny, edge, halfWidth, opacity};
    const Vertex b1{bx - nx, by - ny, -edge, halfWidth, opacity};
    vertices_.insert(vertices_.end(), {a0, a1, b0, b0, a1, b1});
}

bool LineRenderer::draw(ID3D11DeviceContext* context, float width, float height) {
    if (vertices_.empty()) return true;
    if (!upload(context)) return false;

    const View view{width, height, {}};
    context->UpdateSubresource(viewBuffer_.Get(), 0, nullptr, &view, 0, 0);

    const D3D11_VIEWPORT viewport{0, 0, width, height, 0, 1};
    constexpr UINT stride = sizeof(Vertex);
    constexpr UINT offset = 0;
    context->RSSetViewports(1, &viewport);
    context->RSSetState(rasterizer_.Get());
    context->OMSetBlendState(blend_.Get(), nullptr, 0xffffffff);
    context->IASetInputLayout(inputLayout_.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->IASetVertexBuffers(0, 1, vertexBuffer_.GetAddressOf(), &stride, &offset);
    context->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, viewBuffer_.GetAddressOf());
    context->PSSetShader(pixelShader_.Get(), nullptr, 0);
    context->Draw(static_cast<UINT>(vertices_.size()), 0);
    return true;
}

bool LineRenderer::upload(ID3D11DeviceContext* context) {
    const UINT count = static_cast<UINT>(vertices_.size());
    if (count > capacity_) {
        const UINT capacity = std::max(count, capacity_ * 2);
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = capacity * sizeof(Vertex);
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(device_->CreateBuffer(&desc, nullptr, &buffer))) return false;
        vertexBuffer_ = buffer;
        capacity_ = capacity;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context->Map(vertexBuffer_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        return false;
    }
    std::memcpy(mapped.pData, vertices_.data(), count * sizeof(Vertex));
    context->Unmap(vertexBuffer_.Get(), 0);
    return true;
}

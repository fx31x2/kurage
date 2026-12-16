#include "afterimage.h"

#include "shader.h"

using Microsoft::WRL::ComPtr;

namespace {

// 1フレームごとに 39% 薄める。
constexpr char kShader[] = R"(
static const float kFade = 0.39;

Texture2D<float4> image : register(t0);

float4 vsMain(uint id : SV_VertexID) : SV_Position {
    float2 p = float2((id << 1) & 2, id & 2);
    return float4(p.x * 2 - 1, 1 - p.y * 2, 0, 1);
}

float4 psFade() : SV_Target {
    return float4(0, 0, 0, kFade);
}

float4 psCopy(float4 position : SV_Position) : SV_Target {
    return image.Load(int3(position.xy, 0));
}
)";

}  // namespace

bool Afterimage::create(ID3D11Device* device) {
    const ComPtr<ID3DBlob> vs = compileShader(kShader, "vsMain", "vs_4_0");
    const ComPtr<ID3DBlob> fade = compileShader(kShader, "psFade", "ps_4_0");
    const ComPtr<ID3DBlob> copy = compileShader(kShader, "psCopy", "ps_4_0");
    if (!vs || !fade || !copy) return false;

    D3D11_BLEND_DESC blend{};
    auto& target = blend.RenderTarget[0];
    target.BlendEnable = TRUE;
    target.SrcBlend = target.SrcBlendAlpha = D3D11_BLEND_ZERO;
    target.DestBlend = target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

    return SUCCEEDED(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(),
                                                nullptr, &vertexShader_)) &&
           SUCCEEDED(device->CreatePixelShader(fade->GetBufferPointer(), fade->GetBufferSize(),
                                               nullptr, &fadeShader_)) &&
           SUCCEEDED(device->CreatePixelShader(copy->GetBufferPointer(), copy->GetBufferSize(),
                                               nullptr, &copyShader_)) &&
           SUCCEEDED(device->CreateBlendState(&blend, &fadeBlend_));
}

bool Afterimage::resize(ID3D11Device* device, ID3D11DeviceContext* context, UINT width,
                        UINT height) {
    // 8ビットでは薄い残像が消えきらず、跡が残る。
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc, nullptr, &texture)) ||
        FAILED(device->CreateRenderTargetView(texture.Get(), nullptr, &target_)) ||
        FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &source_))) {
        return false;
    }
    viewport_ = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
    constexpr float kClear[4] = {0, 0, 0, 0};
    context->ClearRenderTargetView(target_.Get(), kClear);
    return true;
}

void Afterimage::begin(ID3D11DeviceContext* context) {
    context->OMSetRenderTargets(1, target_.GetAddressOf(), nullptr);
    context->OMSetBlendState(fadeBlend_.Get(), nullptr, 0xffffffff);
    drawFullScreen(context, fadeShader_.Get());
}

void Afterimage::copyTo(ID3D11DeviceContext* context, ID3D11RenderTargetView* target) {
    context->OMSetRenderTargets(1, &target, nullptr);
    context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    context->PSSetShaderResources(0, 1, source_.GetAddressOf());
    drawFullScreen(context, copyShader_.Get());

    // 読み込み元に設定したままだと、次のフレームで描き込めない。
    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none);
}

// 画面全体を覆う三角形を1枚描く。
void Afterimage::drawFullScreen(ID3D11DeviceContext* context, ID3D11PixelShader* pixelShader) {
    context->RSSetViewports(1, &viewport_);
    context->RSSetState(nullptr);
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context->PSSetShader(pixelShader, nullptr, 0);
    context->Draw(3, 0);
}

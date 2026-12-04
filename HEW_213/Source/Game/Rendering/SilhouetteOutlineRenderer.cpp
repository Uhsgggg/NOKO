#include "SilhouetteOutlineRenderer.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/Texture.h"
#include "Game/Objects/FbxObject.h"

#include <DirectXMath.h>
#include <Windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <memory>

#pragma comment(lib, "d3dcompiler.lib")

using Microsoft::WRL::ComPtr;
using namespace DirectX;
using namespace std;

namespace
{
    struct SavedPipelineState
    {
        explicit SavedPipelineState(ID3D11DeviceContext* ctx) : context(ctx)
        {
            ctx->OMGetRenderTargets(1, renderTarget.GetAddressOf(), depthView.GetAddressOf());
            ctx->OMGetDepthStencilState(depthState.GetAddressOf(), &stencilRef);
            ctx->OMGetBlendState(blendState.GetAddressOf(), blendFactor, &sampleMask);
            ctx->RSGetState(rasterState.GetAddressOf());
            ctx->VSGetShader(vertexShader.GetAddressOf(), nullptr, nullptr);
            ctx->PSGetShader(pixelShader.GetAddressOf(), nullptr, nullptr);
            ctx->GSGetShader(geometryShader.GetAddressOf(), nullptr, nullptr);
            ctx->IAGetInputLayout(inputLayout.GetAddressOf());
            ctx->IAGetVertexBuffers(0, 1, vertexBuffer.GetAddressOf(), &stride, &offset);
            ctx->IAGetIndexBuffer(indexBuffer.GetAddressOf(), &indexFormat, &indexOffset);
            ctx->IAGetPrimitiveTopology(&topology);
            ctx->PSGetConstantBuffers(0, 1, pixelCB0.GetAddressOf());
            ctx->PSGetShaderResources(0, 1, pixelSRV0.GetAddressOf());
            ctx->PSGetShaderResources(1, 1, pixelSRV1.GetAddressOf());
        }

        SavedPipelineState(const SavedPipelineState&) = delete;
        SavedPipelineState& operator=(const SavedPipelineState&) = delete;

        ~SavedPipelineState()
        {
            ID3D11ShaderResourceView* nullSRV[2] = { nullptr, nullptr };
            context->PSSetShaderResources(0, 2, nullSRV);

            ID3D11RenderTargetView* rtv = renderTarget.Get();
            context->OMSetRenderTargets(1, &rtv, depthView.Get());
            context->OMSetDepthStencilState(depthState.Get(), stencilRef);
            context->OMSetBlendState(blendState.Get(), blendFactor, sampleMask);
            context->RSSetState(rasterState.Get());

            context->VSSetShader(vertexShader.Get(), nullptr, 0);
            context->PSSetShader(pixelShader.Get(), nullptr, 0);
            context->GSSetShader(geometryShader.Get(), nullptr, 0);
            context->IASetInputLayout(inputLayout.Get());
            ID3D11Buffer* vb = vertexBuffer.Get();
            context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
            context->IASetIndexBuffer(indexBuffer.Get(), indexFormat, indexOffset);
            context->IASetPrimitiveTopology(topology);
            ID3D11Buffer* cb = pixelCB0.Get();
            context->PSSetConstantBuffers(0, 1, &cb);
            ID3D11ShaderResourceView* texture0 = pixelSRV0.Get();
            ID3D11ShaderResourceView* texture1 = pixelSRV1.Get();
            context->PSSetShaderResources(0, 1, &texture0);
            context->PSSetShaderResources(1, 1, &texture1);
        }

        ID3D11DeviceContext* context;
        ComPtr<ID3D11RenderTargetView> renderTarget;
        ComPtr<ID3D11DepthStencilView> depthView;
        ComPtr<ID3D11DepthStencilState> depthState;
        ComPtr<ID3D11BlendState> blendState;
        ComPtr<ID3D11RasterizerState> rasterState;
        ComPtr<ID3D11VertexShader> vertexShader;
        ComPtr<ID3D11PixelShader> pixelShader;
        ComPtr<ID3D11GeometryShader> geometryShader;
        ComPtr<ID3D11InputLayout> inputLayout;
        ComPtr<ID3D11Buffer> vertexBuffer;
        ComPtr<ID3D11Buffer> indexBuffer;
        ComPtr<ID3D11Buffer> pixelCB0;
        ComPtr<ID3D11ShaderResourceView> pixelSRV0;
        ComPtr<ID3D11ShaderResourceView> pixelSRV1;
        UINT stencilRef = 0;
        FLOAT blendFactor[4] = { 0, 0, 0, 0 };
        UINT sampleMask = 0xffffffff;
        UINT stride = 0, offset = 0, indexOffset = 0;
        DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
        D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    };

    struct alignas(16) OutlineSettings
    {
        XMFLOAT4 color;
        XMFLOAT4 info;
    };
    static_assert(sizeof(OutlineSettings) == 32, "OutlineSettings must be 32 bytes");

    struct Renderer
    {
        // 使用する3種類のシェーダー
        ComPtr<ID3D11PixelShader> maskPS;
        ComPtr<ID3D11VertexShader> fullscreenVS;
        ComPtr<ID3D11PixelShader> compositePS;

        // 深度テストの設定
        ComPtr<ID3D11DepthStencilState> depthReadOnly;
        ComPtr<ID3D11DepthStencilState> depthDisabled;

        // 色の合成設定
        ComPtr<ID3D11BlendState> blendDisabled;
        ComPtr<ID3D11BlendState> alphaBlend;

        // 表裏の描画設定
        ComPtr<ID3D11RasterizerState> cullBack;
        ComPtr<ID3D11RasterizerState> cullNone;

        // 輪郭線の色や太さをGPUへ渡す
        ComPtr<ID3D11Buffer> settingsCB;

        // FBXの形を記録するマスク画像
        unique_ptr<RenderTarget> mask;

        // 画像の描画サイズ
        UINT width = 0;
        UINT height = 0;

        // 初期化が成功したか
        bool ready = false;
    };

    // このCPP内で共有するRenderer
    Renderer g_renderer;

    HRESULT LoadPS(const wchar_t* path, ComPtr<ID3D11PixelShader>& out)
    {
        // コンパイル済みシェーダーのデータを格納
        ComPtr<ID3DBlob> blob;

        // .csoファイルの読み込み
        HRESULT hr = D3DReadFileToBlob(path, blob.GetAddressOf());

        if (FAILED(hr)) return hr;

        // GPUで使用するピクセルシェーダーを作成
        return GetDevice()->CreatePixelShader(
            blob->GetBufferPointer(),
            blob->GetBufferSize(),
            nullptr, 
            out.GetAddressOf()
        );
    }

    HRESULT LoadVS(const wchar_t* path, ComPtr<ID3D11VertexShader>& out)
    {
        // コンパイル済みシェーダーのデータを格納
        ComPtr<ID3DBlob> blob;

        // .csoファイルの読み込み
        HRESULT hr = D3DReadFileToBlob(path, blob.GetAddressOf());

        if (FAILED(hr)) return hr;

        // CPUで使用する頂点シェーダーを作成
        return GetDevice()->CreateVertexShader(
            blob->GetBufferPointer(),
            blob->GetBufferSize(),
            nullptr,
            out.GetAddressOf()
        );
    }

    void ShowError(const char* message)
    {
        MessageBoxA(nullptr, message,
            "NOKO Silhouette Outline", MB_OK | MB_ICONERROR);
    }
}

namespace SilhouetteOutlineRenderer
{
    void Shutdown()
    {
        g_renderer = Renderer();
    }

    bool Resize(UINT width, UINT height)
    {
        if (!g_renderer.ready || width == 0 || height == 0) return false;
        if (g_renderer.width == width && g_renderer.height == height && g_renderer.mask)
            return true;

        ID3D11ShaderResourceView* nullSRV = nullptr;
        GetContext()->PSSetShaderResources(0, 1, &nullSRV);
        g_renderer.mask.reset();
        g_renderer.width = 0;
        g_renderer.height = 0;

        unique_ptr<RenderTarget> newMask(new RenderTarget());
        HRESULT hr = newMask->Create(DXGI_FORMAT_R32_FLOAT, width, height);
        if (FAILED(hr))
        {
            ShowError("Cannot create R32_FLOAT outline mask render target.");
            g_renderer.ready = false;
            return false;
        }
        g_renderer.width = width;
        g_renderer.height = height;
        g_renderer.mask = move(newMask);
        return true;
    }

    bool Initialize()
    {
        Shutdown();

        if (!GetDevice() || // GPUリソースなどを作成するため
            !GetContext() || // 描画命令やリソース更新を行うため
            !GetDefaultDSV()) // NOKOが通常描画で使う深度バッファのラッパー
        {
            return false;
        }

        HRESULT hr = LoadPS(
            L"Assets/Shaders/Compiled/SilhouetteMaskPS.cso",
            g_renderer.maskPS
        );
        if (FAILED(hr))
        {
            ShowError("SilhouetteMaskPS.cso cannot be loaded. Check HLSL build output.");
            return false;
        }

        hr = LoadVS(
            L"Assets/Shaders/Compiled/SilhouetteFullscreenVS.cso",
            g_renderer.fullscreenVS
        );
        if (FAILED(hr))
        {
            ShowError("SilhouetteFullscreenVS.cso cannot be loaded. Check HLSL build output.");
            return false;
        }

        hr = LoadPS(
            L"Assets/Shaders/Compiled/SilhouetteCompositePS.cso",
            g_renderer.compositePS
        );
        if (FAILED(hr))
        {
            ShowError("SilhouetteCompositePS.cso cannot be loaded. Check HLSL build output.");
            return false;
        }

        D3D11_DEPTH_STENCIL_DESC depth = {};

        // 深度テストを有効にする
        depth.DepthEnable = TRUE;
        // 深度バッファへの書き込みは禁止
        depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        // 手前、または同じ深度なら描画可能
        depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        // ステンシル機能は使わない
        depth.StencilEnable = FALSE;
        // マスク描画用の深度ステートを作成
        hr = GetDevice()->CreateDepthStencilState(
            &depth,
            g_renderer.depthReadOnly.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create read-only depth state."); return false;
        }

        depth.DepthEnable = FALSE;
        depth.DepthFunc = D3D11_COMPARISON_ALWAYS;
        hr = GetDevice()->CreateDepthStencilState(
            &depth,
            g_renderer.depthDisabled.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create depth-disabled state."); return false;
        }

        D3D11_BLEND_DESC blend = {};

        blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
        blend.RenderTarget[0].DestBlend = D3D11_BLEND_ZERO;
        blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
        blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        blend.RenderTarget[0].BlendEnable = FALSE;
        hr = GetDevice()->CreateBlendState(
            &blend,
            g_renderer.blendDisabled.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create mask blend state."); return false;
        }

        blend.RenderTarget[0].BlendEnable = TRUE;
        blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        hr = GetDevice()->CreateBlendState(
            &blend,
            g_renderer.alphaBlend.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create outline alpha blend state."); return false;
        }

        D3D11_RASTERIZER_DESC raster = {};
        raster.FillMode = D3D11_FILL_SOLID;
        raster.FrontCounterClockwise = FALSE;
        raster.CullMode = D3D11_CULL_BACK;
        raster.DepthClipEnable = TRUE;
        hr = GetDevice()->CreateRasterizerState(
            &raster,
            g_renderer.cullBack.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create cull-back rasterizer."); return false;
        }

        // 合成時だけ矩形の内側を描き、全画面ループを避ける
        raster.CullMode = D3D11_CULL_NONE;
        raster.ScissorEnable = TRUE;
        hr = GetDevice()->CreateRasterizerState(
            &raster,
            g_renderer.cullNone.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create cull-none rasterizer."); return false;
        }

        D3D11_BUFFER_DESC cb = {};

        cb.ByteWidth = sizeof(OutlineSettings);
        cb.Usage = D3D11_USAGE_DEFAULT;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        hr = GetDevice()->CreateBuffer(
            &cb,
            nullptr,
            g_renderer.settingsCB.GetAddressOf()
        );
        if (FAILED(hr)) 
        {
            ShowError("Cannot create outline constant buffer."); return false;
        }

        if (!GetDefaultDSV()->GetResource())
        {
            ShowError("Default scene depth has no shader-resource view.");
            return false;
        }

        g_renderer.ready = true;
        if (!Resize(GetRenderWidth(), GetRenderHeight()))
        {
            g_renderer.ready = false;
            return false;
        }
        return true;
    }

    void Draw(const FbxObject& object)
    {
        if (!g_renderer.ready || !object.IsOutlineEnabled()) return;
        if (!g_renderer.mask && !Resize(GetRenderWidth(), GetRenderHeight())) return;
        if (GetRenderWidth() != g_renderer.width || GetRenderHeight() != g_renderer.height)
        {
            if (!Resize(GetRenderWidth(), GetRenderHeight())) return;
        }

        ID3D11DeviceContext* ctx = GetContext();
        if (!ctx || !GetDefaultDSV() || !GetDefaultDSV()->GetResource()) return;

        // モデルが画面に映っている範囲の周辺だけを輪郭合成する。
        // これにより、背景全体に重い二重ループを実行しなくなる。
        D3D11_RECT outlineRect = {};
        if (!object.GetOutlineScreenRect(outlineRect, g_renderer.width,
            g_renderer.height, object.GetOutlineWidth()))
        {
            return;
        }

        SavedPipelineState restore(ctx);

        ID3D11ShaderResourceView* noTextures[2] = { nullptr, nullptr };
        ctx->PSSetShaderResources(0, 2, noTextures);

        const float clearMask[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
        g_renderer.mask->Clear(clearMask);
        ID3D11RenderTargetView* maskRTV = g_renderer.mask->GetView();
        ID3D11DepthStencilView* sceneDSV = GetDefaultDSV()->GetView();
        ctx->OMSetRenderTargets(1, &maskRTV, sceneDSV);
        ctx->OMSetDepthStencilState(g_renderer.depthReadOnly.Get(), 0);
        const FLOAT factors[4] = { 0, 0, 0, 0 };
        ctx->OMSetBlendState(g_renderer.blendDisabled.Get(), factors, 0xffffffff);
        ctx->RSSetState(g_renderer.cullBack.Get());
        ctx->PSSetShader(g_renderer.maskPS.Get(), nullptr, 0);
        ctx->GSSetShader(nullptr, nullptr, 0);
        object.DrawSilhouetteMask();

        ID3D11RenderTargetView* backbufferRTV = GetDefaultRTV()->GetView();
        ctx->OMSetRenderTargets(1, &backbufferRTV, nullptr);
        ctx->OMSetDepthStencilState(g_renderer.depthDisabled.Get(), 0);
        ctx->OMSetBlendState(g_renderer.alphaBlend.Get(), factors, 0xffffffff);
        ctx->RSSetState(g_renderer.cullNone.Get());

        OutlineSettings settings = {};
        settings.color = object.GetOutlineColor();
        const int widthPx = max(1, min(8, object.GetOutlineWidth()));
        settings.info = XMFLOAT4(float(widthPx), float(g_renderer.width),
            float(g_renderer.height), 0.0001f);
        ctx->UpdateSubresource(g_renderer.settingsCB.Get(), 0, nullptr, &settings, 0, 0);

        ctx->IASetInputLayout(nullptr);
        ID3D11Buffer* noVertexBuffer = nullptr;
        UINT zero = 0;
        ctx->IASetVertexBuffers(0, 1, &noVertexBuffer, &zero, &zero);
        ctx->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(g_renderer.fullscreenVS.Get(), nullptr, 0);
        ctx->GSSetShader(nullptr, nullptr, 0);
        ctx->PSSetShader(g_renderer.compositePS.Get(), nullptr, 0);
        ID3D11Buffer* cb = g_renderer.settingsCB.Get();
        ctx->PSSetConstantBuffers(0, 1, &cb);

        ID3D11ShaderResourceView* textures[2] = {
            g_renderer.mask->GetResource(),
            GetDefaultDSV()->GetResource()
        };
        ctx->PSSetShaderResources(0, 2, textures);
        ctx->Draw(3, 0);
        ctx->PSSetShaderResources(0, 2, noTextures);
    }
}
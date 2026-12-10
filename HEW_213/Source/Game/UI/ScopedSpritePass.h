#pragma once

#include "Engine/Graphics/Sprite.h"
#include "Engine/Graphics/DirectX/DirectX.h"

#include <DirectXMath.h>
#include <wrl/client.h>
#include <cmath>

// 2D描画の間だけ深度・カリング・ブレンドを切り替え、終了時に復元する
// Spriteの行列・シェーダーは各描画側で設定する既存エンジンの規約に従う
class ScopedSpritePass
{
public:
    ScopedSpritePass(float screenWidth, float screenHeight)
        : m_context(GetContext())
    {
        if (!m_context ||
            !std::isfinite(screenWidth) || !std::isfinite(screenHeight) ||
            screenWidth <= 0.0f || screenHeight <= 0.0f)
        {
            m_context = nullptr;
            return;
        }

        m_context->OMGetDepthStencilState(
            m_depthState.GetAddressOf(), &m_stencilReference);
        m_context->RSGetState(m_rasterizerState.GetAddressOf());
        m_context->OMGetBlendState(
            m_blendState.GetAddressOf(), m_blendFactor, &m_sampleMask);
        SetDepthTest(false);
        SetCullingMode(D3D11_CULL_NONE);
        SetBlendMode(BLEND_ALPHA);

        // 左上が原点、Y軸が下方向のピクセル座標系を使用する
        using namespace DirectX;
        XMFLOAT4X4 identityMatrix{};
        XMFLOAT4X4 projectionMatrix{};
        XMStoreFloat4x4(&identityMatrix, XMMatrixIdentity());
        XMStoreFloat4x4(&projectionMatrix, XMMatrixTranspose(
            XMMatrixOrthographicOffCenterLH(
                0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f))
        );
        Sprite::SetWorld(identityMatrix);
        Sprite::SetView(identityMatrix);
        Sprite::SetProjection(projectionMatrix);
        Sprite::SetVertexShader(nullptr);
        Sprite::SetPixelShader(nullptr);
    }

    ~ScopedSpritePass()
    {
        if (!m_context) return;

        DirectX::XMFLOAT4X4 identityMatrix{};
        DirectX::XMStoreFloat4x4(&identityMatrix, DirectX::XMMatrixIdentity());
        Sprite::SetWorld(identityMatrix);
        Sprite::SetTexture(nullptr);
        Sprite::SetUVPos({ 0.0f, 0.0f });
        Sprite::SetUVScale({ 1.0f, 1.0f });
        Sprite::SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
        m_context->OMSetDepthStencilState(m_depthState.Get(), m_stencilReference);
        m_context->RSSetState(m_rasterizerState.Get());
        m_context->OMSetBlendState(m_blendState.Get(), m_blendFactor, m_sampleMask);
        // ComPtrが保持した参照は自動解放される
    }

    ScopedSpritePass(const ScopedSpritePass&) = delete;
    ScopedSpritePass& operator=(const ScopedSpritePass&) = delete;
    bool IsValid() const 
    {
        return m_context != nullptr;
    }

private:
    // 非所有。描画中にデバイスを破棄しないこと
    ID3D11DeviceContext* m_context = nullptr; 

    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterizerState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendState;

    UINT m_stencilReference = 0;
    UINT m_sampleMask = 0;
    
    float m_blendFactor[4] = {};
};

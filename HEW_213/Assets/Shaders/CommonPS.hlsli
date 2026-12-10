#ifndef NOKO_COMMON_PS_HLSLI
#define NOKO_COMMON_PS_HLSLI

//========================================
// ピクセルシェーダーの入力構造体
//========================================

// 基本のピクセルシェーダー入力
struct PS_IN
{
    float4 pos    : SV_POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
};

// ワールド座標も必要なピクセルシェーダー入力
struct PS_IN_WORLD
{
    float4 pos    : SV_POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 wPos   : POSITION0;
};

//========================================
// PS用の定数バッファを読み込む
//========================================

#define NOKO_SHADER_BUFFERS_PS
#include "ShaderConstantBuffers.hlsli"
#undef NOKO_SHADER_BUFFERS_PS

// 基本テクスチャ
Texture2D tex : register(t0);

// テクスチャのサンプリング設定
SamplerState samp : register(s0);

#endif
#ifndef NOKO_COMMON_PS_HLSLI
#define NOKO_COMMON_PS_HLSLI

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

// マテリアル
cbuffer Material : register(b0)
{
    float4 objDiffuse;
    float4 objAmbient;
    float4 objSpecular;
};

// ライト
cbuffer Light : register(b1)
{
    float4 lightDiffuse;
    float4 lightDir;
};

// テクスチャ
Texture2D tex : register(t0);

// サンプラー
SamplerState samp : register(s0);

#endif
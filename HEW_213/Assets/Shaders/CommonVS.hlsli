#ifndef NOKO_COMMON_VS_HLSLI
#define NOKO_COMMON_VS_HLSLI

// 頂点シェーダーの入力
struct VS_IN
{
    float3 pos    : POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
};

// ボーンアニメーション用の入力
struct VS_IN_ANIME
{
    float3 pos    : POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    
    float4 weight : WEIGHT0;
    uint4 index   : INDEX0;
};

// 頂点シェーダーの出力
struct VS_OUT
{
    float4 pos    : SV_POSITION;
    float3 normal : NORMAL0;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;
    float4 wPos   : POSITION0;
};

// 座標変換用の行列
cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
};

#endif
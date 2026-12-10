#ifndef NOKO_SHADER_CONSTANT_BUFFERS_HLSLI
#define NOKO_SHADER_CONSTANT_BUFFERS_HLSLI

//========================================
// NOKO 定数バッファの一元管理
//========================================
//
// VSとPSは別々のスロットを持つ。
// 同じb0でも、VS b0とPS b0は衝突しない。
//
// 通常の3Dモデルで使う定数バッファを管理する。
// 専用の輪郭線描画は個別の宣言を使用する。
//
// 【専用描画の例外】
// VS b0 : SilhouetteBatchTileVSのScreenInfo
// PS b0 : SilhouetteBatchMaskPSのMaskObject
// PS b0 : SilhouetteBatchCompositePSのBatchPalette
// PS b0 : OutlinePSの輪郭線色情報

#if defined(NOKO_SHADER_BUFFERS_VS)

//========================================
// 頂点シェーダー（VS）用
//========================================

// VS b0：モデル・カメラの座標変換行列
cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
};

// VS b1：ボーンアニメーション用の行列
cbuffer Bone : register(b1)
{
    float4x4 bone[200];
};

//========================================
// ピクセルシェーダー（PS）用
//========================================

#elif defined(NOKO_SHADER_BUFFERS_PS)

// PS b0：モデルのマテリアル情報
cbuffer Material : register(b0)
{
    float4 objDiffuse;
    float4 objAmbient;
    float4 objSpecular;
};

// PS b1：ライトの基本情報
cbuffer Light : register(b1)
{
    float4 lightDiffuse;
    float4 lightDir;
};

// PS b2：カメラのワールド座標
cbuffer Camera : register(b2)
{
    float4 cameraPos;
};

// PS b3：フォグの設定
cbuffer FogParam : register(b3)
{
    float4 fogColor;
    float fogStart;
    float fogRange;
    float2 dummy;
};

// PS b4：ワールド共通の点光源
cbuffer WorldPointLight : register(b4)
{
    // xyz：ライト位置、w：有効フラグ
    float4 worldPointerLightPositionEnabled;
};

// PS b5：ノーマルマップの設定
cbuffer NormalMapSettings : register(b5)
{
    float normalEnabled;
    float normalStrength;
    float normalFlipY;
    float normalPadding;
};

#endif

#endif
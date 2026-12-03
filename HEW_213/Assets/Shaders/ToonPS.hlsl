#include "CommonPS.hlsli"

// t0は通常のテクスチャ
// t1にランプテクスチャを追加
Texture2D toonRamp : register(t1);

// 4段階のトゥーンシェーダー
float4 main(PS_IN pin) : SV_TARGET
{
    //========================================
    // テクスチャの色を取得
    //========================================
    
    float4 textureColor = float4(1.0f, 1.0f, 1.0f, 1.0f);
    
    if (objAmbient.a >= 1.0f)
    {
        textureColor = tex.Sample(samp, pin.uv);
    }
    
    //========================================
    // モデル本来の色
    //========================================
    
    float3 baseColor =
		objDiffuse.rgb * textureColor.rgb * pin.color.rgb;
    
    //========================================
    // 光の当たり具合
    //========================================
    
    float3 N = normalize(pin.normal);
    float3 L = normalize(-lightDir.xyz);
    
    float lightAmount = saturate(dot(N, L));
    
    //========================================
    // ランプテクスチャから明るさを取得
    //========================================
    
    // 光の当たり具合を画像のX座標に変換
    int rampX = (int)(lightAmount * 255.0f);
    
    // ランプテクスチャの読み込みはStaticFbxModel.cppで処理する
    float brightness = toonRamp.Load(int3(rampX, 0, 0)).r;
    
    //========================================
    // 色と明るさを掛け合わせる
    //========================================
    
    float3 finalColor =
        saturate(baseColor * lightDiffuse.rgb * brightness);
    
    finalColor = saturate(finalColor);
    
    // 簡易ガンマ補正
    finalColor = pow(finalColor, 1.0f / 2.2f);
    
    //========================================
    // 最終色を返す
    //========================================
    
    float alpha =
        objDiffuse.a * textureColor.a * pin.color.a;
    
    return float4(finalColor, alpha);
}
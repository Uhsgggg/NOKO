#include "CommonPS.hlsli"

// t0：通常のカラーテクスチャ
// t1：トゥーンランプテクスチャ
Texture2D toonRamp : register(t1);

// 点光源の位置と有効フラグを受け取る（xyz：ワールド座標、w：有効状態）
// ノーマルマップの有無にかかわらず同じ光源を使用する
cbuffer ToonPointLight : register(b3)
{
	float4 toonLightPositionEnabled;
};

// ピクセルのワールド座標からライトに向かう方向を計算する
float3 GetToonLightDirection(float3 worldPosition)
{
    // 点光源を使わない場合は既存の平行光源に戻す
	float3 direction = normalize(-lightDir.xyz);
	if (toonLightPositionEnabled.w > 0.5f)
	{
		float3 toLight = toonLightPositionEnabled.xyz - worldPosition;
		float distanceSquared = dot(toLight, toLight);

        // ライトとピクセルが同じ位置の場合は0除算を避ける
		if (distanceSquared > 0.000001f)
		{
			direction = toLight * rsqrt(distanceSquared);
		}
	}
	return direction;
}

// ノーマルマップを使用しない従来のトゥーン描画
// 4段階のトゥーンシェーダー
float4 main(PS_IN_WORLD pin) : SV_TARGET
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
	float3 L = GetToonLightDirection(pin.wPos.xyz);
    
	float lightAmount = saturate(dot(N, L));
    
    //========================================
    // ランプテクスチャから明るさを取得
    //========================================
    
    // 光の当たり具合を画像のX座標に変換
	int rampX = (int) (lightAmount * 255.0f);
    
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
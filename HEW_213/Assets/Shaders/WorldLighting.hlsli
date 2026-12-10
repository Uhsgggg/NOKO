#ifndef NOKO_WORLD_LIGHTING_HLSLI
#define NOKO_WORLD_LIGHTING_HLSLI

// 光源の定数バッファ定義を読み込む
#include "CommonPS.hlsli"

// ライトの定数バッファは
// ShaderConstantBuffers.hlsliで宣言する

// モデル表面からライトに向かう方向を計算する
float3 GetWorldLightDirection(float3 worldPosition)
{
	// 初期状態では平行光源の方向を使用する
	float3 direction = normalize(-lightDir.xyz);
	
	// 点光源が有効な場合
	if(worldPointerLightPositionEnabled.w > 0.5f)
	{
		// 表面からライトへのベクトルを計算する
		float3 toLight =
		worldPointerLightPositionEnabled.xyz - worldPosition;
		
		// ベクトルの長さの二乗を求める
		float distanceSquared = dot(toLight, toLight);
		
		// ゼロ除算を防ぐ
		if(distanceSquared > 0.000001f)
		{
			// ベクトルの長さを正規化する
			direction = toLight * rsqrt(distanceSquared);
		}
	}
	
	// 最終的な光源方向を返す
	return direction;
}

#endif
#include "CommonPS.hlsli"

// t0：通常のテクスチャ
// t1：ランプテクスチャ
// t2：ノーマルマップ
Texture2D toonRamp : register(t1);
Texture2D normalMap : register(t2);

// ノーマルマップ専用の設定
cbuffer NormalMapSettings : register(b2)
{
	float normalEnabled;
	float normalStrength;
	float normalFlipY;
	float normalPadding;
};

//========================================
// ノーマルマップからワールド空間法線を求める
//========================================
float3 CalculateNormal(PS_IN_WORLD pin)
{
    // 既存の頂点法線
	float3 N = normalize(pin.normal);
    
    // ノーマルマップがなければ従来の法線を使用
	if (normalEnabled < 0.5f) return N;

    // 画面上で隣接するピクセルの座標変化
	float3 dpdx = ddx(pin.wPos.xyz);
	float3 dpdy = ddy(pin.wPos.xyz);

    // UV座標の変化
	float2 duvdx = ddx(pin.uv);
	float2 duvdy = ddy(pin.uv);

    // UV座標とワールド座標の対応関係
	float determinant =
        duvdx.x * duvdy.y -
        duvdx.y * duvdy.x;

    // UVがつぶれている場所では通常の法線を使用
	if (abs(determinant) < 0.00000001f)
	{
		return N;
	}

    //====================================
    // T : U方向の接線
    // B : V方向の接線
    // N : 面の法線
    //====================================

	float3 tangent =
        (dpdx * duvdy.y - dpdy * duvdx.y)
        / determinant;

	float3 bitangent =
        (dpdy * duvdx.x - dpdx * duvdy.x)
        / determinant;

    // TをNと直交するように修正
	tangent -= N * dot(N, tangent);

	float tangentLengthSq =
        dot(tangent, tangent);

	if (tangentLengthSq < 0.00000001f)
	{
		return N;
	}

	tangent *= rsqrt(tangentLengthSq);

    // Bを直交するように作り直す
	float3 B = normalize(cross(N, tangent));

    // UVの左右反転などに対応
	if (dot(B, bitangent) < 0.0f)
	{
		B = -B;
	}

    //====================================
    // ノーマルマップを読み込む
    //====================================

	float3 mapNormal =
        normalMap.Sample(samp, pin.uv).rgb;

    // 0～1を-1～1へ変換
	mapNormal = mapNormal * 2.0f - 1.0f;

    // DirectX/OpenGLの緑成分の違いを調整
	mapNormal.y *= normalFlipY;

    // 凹凸の強さ
	mapNormal.xy *= normalStrength;

	mapNormal = normalize(mapNormal);

    // TBNの3方向を使用してワールド空間に変換
	return normalize(
        tangent * mapNormal.x +
        B * mapNormal.y +
        N * mapNormal.z
    );
}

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
    
	float3 N = CalculateNormal(pin);
	float3 L = GetToonLightDirection(pin.wPos.xyz);
    
	float lightAmount = saturate(dot(N, L));
    
    //========================================
    // ランプテクスチャから明るさを取得
    //========================================
    
    // 光の当たり具合を画像のX座標に変換
	int rampX = (int) (lightAmount * 255.0f);
    
    // ランプテクスチャの読み込みはFBXモデルの描画側で処理する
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
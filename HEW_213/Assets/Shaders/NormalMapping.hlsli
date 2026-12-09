#ifndef NOKO_NORMAL_MAPPING_HLSLI
#define NOKO_NORMAL_MAPPING_HLSLI

#include "CommonPS.hlsli"

// ノーマルマップをt2から読み込む
Texture2D normalMap : register(t2);

// ノーマルマップの定数バッファは
// ShaderConstantBuffers.hlsliで宣言する

// ノーマルマップを使用した法線を計算する
float3 GetSurfaceNormal(PS_IN_WORLD pin)
{
    // モデル本来の法線を取得する
	float3 N = normalize(pin.normal);

    // ノーマルマップが無効なら通常の法線を返す
	if (normalEnabled < 0.5f)
	{
		return N;
	}

    // 隣接ピクセル間のワールド座標の変化量
	float3 dpdx = ddx(pin.wPos.xyz);
	float3 dpdy = ddy(pin.wPos.xyz);

    // 隣接ピクセル間のUV座標の変化量
	float2 duvdx = ddx(pin.uv);
	float2 duvdy = ddy(pin.uv);

    // UVの変化量から行列式を求める
	float determinant =
        duvdx.x * duvdy.y -
        duvdx.y * duvdy.x;

    // UVが退化している場合は元の法線を使用する
	if (abs(determinant) < 0.00000001f)
	{
		return N;
	}

    // U方向とV方向の接線を求める
	float3 tangent =
        (dpdx * duvdy.y - dpdy * duvdx.y)
        / determinant;

	float3 bitangent =
        (dpdy * duvdx.x - dpdx * duvdy.x)
        / determinant;

    // 接線から法線方向の成分を取り除く
	tangent -= N * dot(N, tangent);

	float tangentLengthSquared =
        dot(tangent, tangent);

	if (tangentLengthSquared < 0.00000001f)
	{
		return N;
	}

    // 接線を正規化する
	tangent *= rsqrt(tangentLengthSquared);

    // 接線と法線から従法線を求める
	float3 B = normalize(cross(N, tangent));

    // UVの向きに合わせて従法線を補正する
	if (dot(B, bitangent) < 0.0f)
	{
		B = -B;
	}

    // ノーマルマップのRGB値を-1～1に変換する
	float3 mapNormal =
        normalMap.Sample(samp, pin.uv).rgb
        * 2.0f - 1.0f;

    // 緑チャンネルの向きを調整する
	mapNormal.y *= normalFlipY;

    // ノーマルマップの凹凸の強さを変更する
	mapNormal.xy *= normalStrength;

    // 法線の長さを1に正規化する
	mapNormal = normalize(mapNormal);

    // 接空間の法線をワールド空間へ変換する
	return normalize(
        tangent * mapNormal.x +
        B * mapNormal.y +
        N * mapNormal.z
    );
}

#endif
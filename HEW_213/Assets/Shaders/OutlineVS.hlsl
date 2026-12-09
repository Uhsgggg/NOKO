#include "CommonVS.hlsli"

// アウトラインの頂点シェーダー
VS_OUT main(VS_IN vin)
{
    VS_OUT vout;
    
    //========================================
    // 輪郭線の太さ
    //========================================
    
    const float outlineWidth = 0.06f;
    
    //========================================
    // 頂点を法線方向に膨らませる
    //========================================
    
    float3 normal = normalize(vin.normal);
    
    float3 expandedPosition = vin.pos + normal * outlineWidth;
    
    //========================================
    // 座標変換
    //========================================
    
	float4 worldPosition =
        mul(float4(expandedPosition, 1.0f), world);

	vout.wPos = worldPosition;

	vout.pos = mul(worldPosition, view);
	vout.pos = mul(vout.pos, proj);
    
    //========================================
    // 頂点情報
    //========================================

	vout.normal = mul(vin.normal, (float3x3) world);

	vout.uv = vin.uv;
	vout.color = vin.color;

	return vout;
}
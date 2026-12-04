#include "CommonPS.hlsli"

float4 main(PS_IN pin) : SV_TARGET
{
	// UV座標を取得
    float2 uv = pin.uv;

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
    // ambient（環境光）
    //========================================
    
    const float ambientStrength = 0.35f;

    float brightness =
        ambientStrength +
		(1.0f - ambientStrength) * lightAmount;

    //========================================
    // 色と明るさを掛け合わせる
    //========================================
    
    float3 finalColor =
        saturate(baseColor * lightDiffuse.rgb * brightness);

	// 簡易ガンマ補正
    finalColor = pow(finalColor, 1.0f / 2.2f);
    
    //========================================
    // 最終色を返す
    //========================================

    return float4(
    finalColor, objDiffuse.a * textureColor.a * pin.color.a
    );
}
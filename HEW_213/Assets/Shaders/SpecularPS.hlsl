#include "CommonPS.hlsli"
#include "Camera.hlsli"
#include "WorldLighting.hlsli"
#include "NormalMapping.hlsli"

// Lambert + Phongのライティング
float4 main(PS_IN_WORLD pin) : SV_TARGET
{
    // ========================================
    // テクスチャとモデルの基本色
    // ========================================
    
    float4 textureColor = float4(1.0f, 1.0f, 1.0f, 1.0f);
    
    // 現在はambient.aを
    // テクスチャの有無の判定に使用している
    if (objAmbient.a >= 1.0f)
    {
        textureColor = tex.Sample(samp, pin.uv);
    }
    
    float3 baseColor =
        objDiffuse.rgb * textureColor.rgb * pin.color.rgb;
    
    // ========================================
    // ライティング用の3つの方向
    // ========================================
    
    // N：表面の法線
    float3 N = GetSurfaceNormal(pin);
    // L：表面から光源へ向かう方向
	float3 L = GetWorldLightDirection(pin.wPos.xyz);
    // V：表面からカメラへ向かう方向
    float3 V = normalize(cameraPos.xyz - pin.wPos.xyz);
    
    // ========================================
    // Lambert（拡散反射）
    // ========================================
    
    float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);

    // ========================================
    // Ambient（簡易拡散光）
    // ========================================
    
    const float ambientStrength = 0.35f;
    
    float3 ambientColor =
        baseColor * lightDiffuse.rgb * ambientStrength;
    
    // ========================================
    // Diffuse（拡散反射色）
    // ========================================
    
    float3 diffuseColor = 
        baseColor * 
        lightDiffuse.rgb *
        (1.0f - ambientStrength) *
        dotNL;
    
    // ========================================
    // Phong（鏡面反射）
    // ========================================
    
    // 入社する光を法線で反射させる
    float3 R = reflect(-L, N);

    // 反射方向とカメラ方向の一致度
    float dotRV = saturate(dot(R, V));
    
    // 光沢の鋭さ
    float shininess = max(objSpecular.a, 1.0f);
    
    // 光が表面に当たっている場合だけ反射
    float specularAmount = 0.0f;
    
    if (dotNL > 0.0f)
    {
        specularAmount = pow(dotRV, shininess);
    }
    
    float3 specularColor =
        objSpecular.rgb * lightDiffuse.rgb * specularAmount;
    
    // ========================================
    // 最終色
    // ========================================
    
    float3 finalColor =
        ambientColor + diffuseColor + specularColor;
    
    finalColor = saturate(finalColor);
    
    // 簡易ガンマ補正
    finalColor = pow(finalColor, 1.0f / 2.2f);
    
    // ========================================
    // 最終色を返す
    // ========================================
    
    float alpha =
        objDiffuse.a * textureColor.a * pin.color.a;
    
    return float4(finalColor, alpha);
}
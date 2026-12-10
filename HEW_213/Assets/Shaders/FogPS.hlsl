#include "CommonPS.hlsli"
#include "Camera.hlsli"
#include "WorldLighting.hlsli"
#include "NormalMapping.hlsli"

// FogParam(b3)‚Í‹¤’Êƒtƒ@ƒCƒ‹‚ÅéŒ¾‚·‚é

float4 main(PS_IN_WORLD pin) : SV_TARGET
{
    float4 color = float4(1.0f, 1.0f, 1.0f, 1.0f);
    
    if (objAmbient.a >= 1.0f)
    {
        color = tex.Sample(samp, pin.uv);
    }
    
    float3 N = GetSurfaceNormal(pin);
    float3 L = GetWorldLightDirection(pin.wPos.xyz);
    
    float dotNL = saturate((dot(N, L) + 0.5f) / 1.5f);
    
    float3 diffuse = objDiffuse.rgb * lightDiffuse.rgb;
    float3 ambient = objAmbient.rgb * lightDiffuse.rgb;
    
    color.rgb *= saturate(diffuse * dotNL + ambient);
    
    float vLen = length(pin.wPos.xyz - cameraPos.xyz);
    
    color.rgb = lerp(color.rgb, fogColor.rgb, 
                    saturate((vLen - fogStart) / fogRange));
    
    return color;
}
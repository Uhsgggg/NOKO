#include "CommonVS.hlsli"

VS_OUT main(VS_IN vin)
{
    VS_OUT vout;
    
    // 3D座標を4成分に変換
    vout.pos    = float4(vin.pos, 1.0f);
    
    // モデル座標→ワールド座標
    vout.pos    = mul(vout.pos, world);

    // ワールド座標を保存
    vout.wPos   = vout.pos;
    
    // ワールド座標→ビュー座標
    vout.pos    = mul(vout.pos, view);

    // ビュー座標→クリップ座標
    vout.pos    = mul(vout.pos, proj);
    
    // 法線をワールド空間へ変換
    vout.normal = mul(vin.normal, (float3x3) world);
    
    // UV座標を引き継ぐ
    vout.uv     = vin.uv;
    
    // 頂点カラーを引き継ぐ
    vout.color  = vin.color;
    
    // 計算結果をGPUの次の処理へ渡す
    return vout;
}
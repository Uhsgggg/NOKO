//========================================
// ScreenProjection.h
// 
// 3D空間上のワールド座標を、
// 2D空間上のスクリーン座標に変換する。
// 
// ＜使用用途＞
// ・プレイヤーの進行方向を示す矢印
// ・雑魚敵のダメージ表示
// ・キャラクターの頭上に表示する攻撃倍率
// 
// inline関数として定義しているため、
// cppファイルを作成する必要はない。
//========================================
#pragma once

#include "Engine/Camera/Camera.h"
#include "Engine/Graphics/DirectX/DirectX.h"
#include "Game/Systems/GameTypes.h"

#include <cmath>

inline bool ProjectToClient(
	Camera& camera,
	const DirectX::XMFLOAT3& worldPosition,
	ClientPoint& outScreenPosition)
{
    using namespace DirectX;
    // 描画領域が無効な場合は変換しない
    if (!GetRenderWidth() || !GetRenderHeight()) return false;
    // カメラのビュー行列と射影行列を取得
    const auto viewMatrix = 
        camera.GetViewMatrix(false),
        projMatrix = camera.GetProjectionMatrix(false);
    // ワールド座標をクリップ座標へ変換
    const XMVECTOR clipPosition =
        XMVector3Transform(XMLoadFloat3(&worldPosition),
            XMLoadFloat4x4(&viewMatrix) * XMLoadFloat4x4(&projMatrix));
    // 透視除算に使用するW成分を取得
    const float clipW = XMVectorGetW(clipPosition);
    // ゼロ除算や不正な座標変換を防止
    if (!std::isfinite(clipW) || clipW <= 0.00001f) return false;
    // 透視除算を行い、正規化デバイス座標へ変換
    const float ndcX = XMVectorGetX(clipPosition) / clipW,
                ndcY = XMVectorGetY(clipPosition) / clipW,
                ndcZ = XMVectorGetZ(clipPosition) / clipW;
    // 座標が正常な数値であるか確認
    if (!std::isfinite(ndcX) ||
        !std::isfinite(ndcY) ||
        !std::isfinite(ndcZ) ||
        // カメラの描画可能な奥行き範囲を確認
        ndcZ < 0 || ndcZ>1) return false;
    // 正規化デバイス座標をスクリーン座標へ変換し、結果を出力
    outScreenPosition = {
        (ndcX + 1) * 0.5f * GetRenderWidth(),
        (1 - ndcY) * 0.5f * GetRenderHeight()
    };

    return true;
}
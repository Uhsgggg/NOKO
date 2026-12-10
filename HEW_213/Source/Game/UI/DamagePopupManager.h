#pragma once

#include "Game/UI/HudRenderer.h"

#include <DirectXMath.h>
#include <vector>
#include <cstddef>

class Camera;

//発生位置・ダメージ・経過時間だけを保持する
// 敵のポインタは保存しない
class DamagePopupManager
{
public:
    // 発生位置・ダメージ
    void Spawn(const DirectX::XMFLOAT3& worldPosition, int damage);
    // 経過時間
    void Update(float deltaTime);
    void Clear();

public:
    std::vector<HudDamageNumber> BuildView(Camera& camera) const;

private:
    // 頭上表示 
    struct Popup
    {
        DirectX::XMFLOAT3 worldPosition;
        int damage;
        float elapsedSeconds;
    };

private:
    std::vector<Popup> m_popups;
    // 表示時間（秒）
    static constexpr float Lifetime = 1.5f;
    // 基準画面での上昇速度（ピクセル/秒）
    static constexpr float RiseSpeed = 45.0f;
    // 頭上への高さ（ワールド単位）
    static constexpr float HeadOffset = 0.7f;
    // 大量発生時の上限
    static constexpr std::size_t MaximumPopupCount = 256;

};

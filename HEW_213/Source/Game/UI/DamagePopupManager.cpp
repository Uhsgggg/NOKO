#include "DamagePopupManager.h"

#include "ScreenProjection.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;
using namespace std;

void DamagePopupManager::Spawn(const XMFLOAT3& worldPosition, int damage)
{
    if (damage <= 0 || !isfinite(worldPosition.x) ||
        !isfinite(worldPosition.y) || !isfinite(worldPosition.z))
    {
        return;
    }

    XMFLOAT3 popupWorldPosition = worldPosition;
    popupWorldPosition.y += HeadOffset;
    if (!isfinite(popupWorldPosition.y)) return;
    
    // 上限に達したら最も古い表示を消す。敵の生存状態には依存しない
    if (m_popups.size() >= MaximumPopupCount)
    {
        m_popups.erase(m_popups./*もっとも古いデータの位置*/());
    }
    
    m_popups./*新しい要素を末尾に追加する*/({popupWorldPosition, damage, 0.0f});
}

void DamagePopupManager::Update(float deltaTime)
{
    if (!isfinite(deltaTime) || deltaTime <= 0.0f)
    {
        return;
    }
    if (deltaTime >= Lifetime)
    {
        Clear();
        return;
    }
    for (Popup& popup : m_popups)
    {
        popup.elapsedSeconds += deltaTime;
    }
    // 寿命を過ぎた要素をまとめて削除する
    m_popups.erase(remove_if(m_popups.begin(), m_popups.end(),
        [](const Popup& popup)
        {
            return popup.elapsedSeconds >= Lifetime;
        }
    ), m_popups.end());
}

void DamagePopupManager::Clear()
{
    m_popups.clear();
}

vector<HudDamageNumber> DamagePopupManager::BuildView(Camera& camera) const
{
    vector<HudDamageNumber> damageNumbers;
    damageNumbers.reserve(m_popups.size());
    const float screenHeight = static_cast<float>(GetRenderHeight());
    const float screenWidth = static_cast<float>(GetRenderWidth());
    if (screenHeight <= 0.0f || screenWidth <= 0.0f)
    {
        return damageNumbers;
    }
    const float displayScale = (min)(screenWidth / HudLayout::Width,
        screenHeight / HudLayout::Height);
    for (const Popup& popup : m_popups)
    {
        ClientPoint screenPosition{};
        if (!ProjectToClient(camera, popup.worldPosition, screenPosition))
        {
            continue;
        }
        // 上方向は画面Yの減少。時間経過に合わせて透明度も減少させる
        screenPosition.y -= RiseSpeed * popup.elapsedSeconds * displayScale;
        const float lifetimeRatio = popup.elapsedSeconds / Lifetime;
        const float alpha = (max)(0.0f, 1.0f - lifetimeRatio);
        damageNumbers.push_back({ screenPosition, popup.damage, alpha });
    }
    return damageNumbers;
}

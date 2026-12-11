#include "SceneGame.h"

#include "Engine/Audio/AudioManager.h"

#include "Game/Components/ColliderComponent.h"
#include "Game/Components/ExplosionGimmickComponent.h"

#include "Game/Objects/GameObjectFactory.h"

#include <cmath>
#include <string>

using namespace DirectX;
using namespace std;

namespace
{
    //ギミックが出現するまでの待機時間
    constexpr float kGimmickApperDelaySeconds = 0.7f;
    // true : エフェクトの終了を待つ  false : 指定秒数だけ待つ
    constexpr bool kWaitForGimmickPopEffect = false;
    //出現エフェクト再生の高さ
    constexpr float kPopEffectGroundY = 0.0f;

    // 生成時に他の物体と重なっていないか確認する
    bool OverlapsForSpawn(
        GameObject& object,
        GameObject& other)
    {
        auto* pOtherCollider =
            other.GetComponent<ColliderComponent>();

        if (!pOtherCollider ||
            !pOtherCollider->IsEnabled())
        {
            return false;
        }

        const auto& otherConfig =
            pOtherCollider->GetConfig();

        const auto& objectConfig =
            object.GetComponent<ColliderComponent>()->GetConfig();

        // 箱同士の重複判定
        if (objectConfig.shape == ColliderShape::Box &&
            otherConfig.shape == ColliderShape::Box)
        {
            const auto& objectPosition =
                object.GetTransform().position;

            const auto& otherPosition =
                other.GetTransform().position;

            return
                fabs(objectPosition[0] - otherPosition[0])
                <= objectConfig.halfExtent.x +
                otherConfig.halfExtent.x
                &&
                fabs(objectPosition[2] - otherPosition[2])
                <= objectConfig.halfExtent.z +
                otherConfig.halfExtent.z;
        }

        // 球同士、球と箱には既存の判定を使用する
       /* Contact contact;

        return CollisionSystem::Detect(
            object, other, contact);*/

        const bool otherWasActive = other.IsActive();
        if (!otherWasActive)other.SetActive(true);

        Contact contact;
        const bool overlapped = CollisionSystem::Detect(object, other, contact);

        if (!otherWasActive) other.SetActive(false);

        return overlapped;
    }
}

//========================================
// Editorで配置した生成地点を探索する
//========================================
bool SceneGame::FindSpawnPosition(
    GameObject& object,
    SpawnPointType type)
{
    if (!object.GetComponent<ColliderComponent>())
    {
        return false;
    }

    for (const auto& point : m_objects)
    {
        if (!point) continue;

        // 生成地点のコンポーネントを取得する
        const auto* pSpawnPoint =
            point->GetComponent<SpawnPointComponent>();

        // 指定した種類の生成地点だけを使用する
        if (!pSpawnPoint ||
            !pSpawnPoint->IsEnabled() ||
            pSpawnPoint->GetSpawnType() != type)
        {
            continue;
        }

        // Editorで設定した座標を取得する。
        const auto& position =
            point->GetTransform().position;

        // 異常な座標を除外する。
        if (!isfinite(position[0]) ||
            !isfinite(position[1]) ||
            !isfinite(position[2]))
        {
            continue;
        }

        auto& transform = object.GetTransform();

        // 生成する物体に生成地点の座標を設定する
        for (int axis = 0; axis < 3; ++axis)
        {
            transform.position[axis] = position[axis];
        }

        bool free = true;

        // 他の物体と重なっていないか確認する
        for (auto& other : m_objects)
        {
            if (other &&
                other.get() != &object &&
                (other->IsActive() || IsPendingGimmick(other.get())) &&
                !other->HasComponent<SpawnPointComponent>() &&
                OverlapsForSpawn(object, *other))
            {
                free = false;
                break;
            }
        }

        // 空いている生成地点が見つかった
        if (free)
        {
            return true;
        }
    }

    // 使用可能な生成地点が存在しなかった
    return false;
}

//========================================
// ギミック壁の生成
//========================================
bool SceneGame::SpawnGimmick()
{
    auto pGimmick = GameObjectFactory::CreateGimmick();

    if (!pGimmick) return false;

    // Editorで登録したギミック用の生成地点を利用する
    if (!FindSpawnPosition(
        *pGimmick, SpawnPointType::Gimmick))
    {
        return false;
    }

    string name;
    bool exists;

    do
    {
        name = "WaveGimmick_" +
            to_string(++m_gimmickSpawnSerial);

        exists = false;

        for (const auto& object : m_objects)
        {
            if (object && object->GetName() == name)
            {
                exists = true;
                break;
            }
        }

    } while (exists);

    pGimmick->SetName(name);

    pGimmick->SaveInitialTransform();

    //出現エフェクトを再生して、ハンドルを保存
    if (m_efkManager != nullptr && m_ExplosionPopEffect != nullptr)
    {
        const auto& position = pGimmick->GetTransform().position;

        //生成地点の高さでなく床の高さで再生
        const Effekseer::Handle handle = m_efkManager->Play( m_ExplosionPopEffect, position[0], position[1], position[2]);

        //再生できた時だけ、着地するまで出現を待つ
        if (handle != -1)
        {
            pGimmick->SetActive(false);

            m_pendingGimmicks.push_back({ pGimmick.get(), handle, kGimmickApperDelaySeconds });
        }
    }


    m_objects.push_back(move(pGimmick));

    return true;
}

//========================================
// ギミックの反射通知を消費する
//========================================
void SceneGame::ApplyGimmickNotices(
    const vector<GimmickHitNotice>& notices)
{
    for (const auto& notice : notices)
    {
        if (!notice.hitObject || !notice.gimmick)
        {
            continue;
        }

        if (!notice.hitObject->IsActive() ||
            !notice.gimmick->IsActive())
        {
            continue;
        }

        auto* pGimmick = 
            notice.gimmick->GetComponent<ExplosionGimmickComponent>();

        if (!pGimmick || !pGimmick->IsEnabled())
        {
            continue;
        }

        pGimmick->Explode(
            *notice.hitObject,
            notice.reflectionNormal,
            m_objects
        );

        // 爆発で倒した雑魚敵の場所でエフェクト再生
        for (const GameObject* pDefeated : pGimmick->GetDefeatedEnemies())
        {
            // 爆発音を再生する
            AudioManager::PlaySE(SoundID::Explosion1, 2.0f);

            PlayEnemyDeadEffect(*pDefeated);
        }

        // ギミック壁が爆発した場合
        if (pGimmick->HasExploded())
        {
            // 爆発音を再生する
            AudioManager::PlaySE(SoundID::Explosion1, 2.0f);

            // 爆発エフェクトを再生する
            if (m_efkManager != nullptr &&
                m_ExplosionEffect != nullptr)
            {
                const auto& position =
                    notice.gimmick->GetTransform().position;

                m_efkManager->Play(
                    m_ExplosionEffect,
                    position[0],
                    position[1],
                    position[2]
                );
            }
        }
    }
}

bool SceneGame::IsPendingGimmick(const GameObject* pObject) const
{
    for (const auto& pending : m_pendingGimmicks)
    {
        if (pending.pObject == pObject)
        {
            return true;
        }
    }
    return false;
}

void SceneGame::UpdatePendingGimmicks(float deltaTime)
{
    for (auto it = m_pendingGimmicks.begin(); it != m_pendingGimmicks.end();)
    {
        //待機時間を進める
        it->remainingSeconds -= deltaTime;

        //出現エフェクトが再生中か確認
        const bool effectPlaying =
            kWaitForGimmickPopEffect &&
            m_efkManager != nullptr &&
            it->effectHandle != -1 &&
            m_efkManager->Exists(it->effectHandle);

        //待機時間と再生が終了されたら出現
        if (it->remainingSeconds <= 0.0f && !effectPlaying)
        {
            it->pObject->SetActive(true);

            it = m_pendingGimmicks.erase(it);
        }
        else
        {
            ++it;
        }
    }
}
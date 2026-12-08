#include "SceneGame.h"

#include "Game/Components/ColliderComponent.h"
#include "Game/Components/ExplosionGimmickComponent.h"

#include "Game/Objects/PrimitiveObject.h"

#include <cmath>
#include <string>

using namespace DirectX;
using namespace std;

namespace
{
    // ギミック壁の大きさ
    constexpr float kGimmickSize = 1.0f;
    constexpr float kGimmickHeight = 1.0f;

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
        Contact contact;

        return CollisionSystem::Detect(
            object, other, contact);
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
                other->IsActive() &&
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
    // 仮の箱モデルを生成する（モデルが完成したら置き換える）
    auto pGimmick =
        make_unique<PrimitiveObject>(PrimitiveShape::Box);

    // 当たり判定の設定
    ColliderConfig config;
    // 当たり判定は通常の壁と同じ
    config.role = GameRole::Wall;
    config.shape = ColliderShape::Box;

    config.halfExtent =
    {
        kGimmickSize * 0.5f,
        kGimmickSize * 0.5f
    };

    // 当たり判定を追加する
    auto pCollider =
        make_unique<ColliderComponent>(pGimmick.get());

    pCollider->Configure(config);

    pGimmick->AddComponent(move(pCollider));

    // 爆発ギミックの機能を追加する
    pGimmick->AddComponent(
        make_unique<ExplosionGimmickComponent>(
            pGimmick.get()
        )
    );

    // 位置と大きさを設定する
    auto& transform = pGimmick->GetTransform();

    transform.position[1] = kGimmickHeight * 0.5f;

    transform.scale[0] = kGimmickSize;
    transform.scale[1] = kGimmickHeight;
    transform.scale[2] = kGimmickSize;

    // Editorで登録したギミック用の生成地点を利用する
    if (!FindSpawnPosition(*pGimmick, SpawnPointType::Gimmick))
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
            }
        }

    } while (exists);

    pGimmick->SetName(name);

    pGimmick->SetColor(
        XMFLOAT4(1.0f, 0.45f, 0.1f, 1.0f));

    pGimmick->SaveInitialTransform();

    m_objects.push_back(move(pGimmick));

    return true;
}
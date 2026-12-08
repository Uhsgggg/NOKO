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

    // ギミックを生成する範囲
    constexpr int kMinSpawnX = -4;
    constexpr int kMaxSpawnX = 4;

    constexpr int kMinSpawnZ = -2;
    constexpr int kMaxSpawnZ = 2;

    // 生成位置を探索する間隔
    constexpr int kSpawnStep = 2;

    // 生成時に他の物体と重なっていないか確認する
    bool OverlapsForSpawn(
        GameObject& gimmick,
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

        // 箱同士の重複判定
        if (otherConfig.shape == ColliderShape::Box)
        {
            const auto& gimmickConfig =
                gimmick.GetComponent<ColliderComponent>()
                ->GetConfig();

            const auto& gimmickPosition =
                gimmick.GetTransform().position;

            const auto& otherPosition =
                other.GetTransform().position;

            return
                fabs(
                    gimmickPosition[0] - otherPosition[0]) <=
                gimmickConfig.halfExtent.x +
                otherConfig.halfExtent.x
                &&
                fabs(
                    gimmickPosition[2] - otherPosition[2]) <=
                gimmickConfig.halfExtent.z +
                otherConfig.halfExtent.z;
        }

        // 球と箱の判定には既存の衝突判定を利用する。
        Contact contact;

        return CollisionSystem::Detect(
            gimmick, other, contact);
    }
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

    // フィールド内の空いている場所を探索する
    for (int z = kMinSpawnZ; z <= kMaxSpawnZ; z += kSpawnStep)
    {
        for (int x = kMinSpawnX; x <= kMaxSpawnX; x += kSpawnStep)
        {
            transform.position[0] = static_cast<float>(x);
            transform.position[2] = static_cast<float>(z);

            bool free = true;

            // 他の物体と重なっていないか確認する。
            for (auto& other : m_objects)
            {
                if (other &&
                    other->IsActive() &&
                    OverlapsForSpawn(*pGimmick, *other))
                {
                    free = false;
                    break;
                }
            }

            // 重なっていた場合は次の候補へ進む。
            if (!free) continue;

            // 重複しない名前を作成する。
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

            // 通常の壁と区別するためオレンジ色にする。
            pGimmick->SetColor(
                XMFLOAT4(1.0f, 0.45f, 0.1f, 1.0f)
            );

            pGimmick->SaveInitialTransform();

            // ゲーム内のオブジェクトとして登録する。
            m_objects.push_back(move(pGimmick));

            return true;
        }
    }

    // 空き位置が存在しなかった。
    return false;
}
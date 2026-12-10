#include "ExplosionGimmickComponent.h"
#include "Engine/Scene/GameObject.h"
#include "Game/Components/BallMotionComponent.h"
#include "Game/Components/ColliderComponent.h"
#include "Game/Components/HealthComponent.h"
#include <cmath>

using namespace DirectX;
using namespace std;

namespace
{
	//有効なコンポーネントのみ取得する
	template <class T>
	T* Enabled(GameObject& object)
	{
		T* p = object.GetComponent<T>();
		if (!p || !p->IsEnabled())
		{
			return nullptr;
		}
		return p;
	}

	//指定した役職(Player,Enemy)か調べる
	bool HasRole(GameObject& object, GameRole role)
	{
		auto* pCollider = Enabled<ColliderComponent>(object);
		return pCollider && pCollider->GetConfig().role == role;
	}

	//XY平面でのベクトルの長さを計算
	float LengthOf(BoardVec2 vector)
	{
		return sqrt(vector.x * vector.x + vector.z * vector.z);
	}
}

ExplosionGimmickComponent::ExplosionGimmickComponent(GameObject* pOwner)
	: Component(pOwner)
{
}

unique_ptr<Component> 
	ExplosionGimmickComponent::Clone(GameObject* pNewOwner) const
{
	auto pCopy =
		make_unique<ExplosionGimmickComponent>(pNewOwner);

	pCopy->m_explosionRadius = m_explosionRadius;
	pCopy->m_blastSpeed = m_blastSpeed;
	pCopy->m_speedMultiplier = m_speedMultiplier;
	pCopy->m_explosionDamage = m_explosionDamage;

	pCopy->SetEnabled(IsEnabled());

	return pCopy;
}

void ExplosionGimmickComponent::Explode(
	GameObject& hitObject,
	BoardVec2 reflectionNormal,
	const std::vector<std::unique_ptr<GameObject>>& objects)
{
	//前回の爆発で倒した雑魚敵の記録を消す
	m_defeatedEnemies.clear();

	if (!m_pOwner ||
		!m_pOwner->IsActive() ||
		!IsEnabled() ||
		m_hasExploded)
	{
		return;
	}

	// 多重発動の防止
	m_hasExploded = true;

	// 反射したオブジェクトの加速
	if (auto* pHitMotion = Enabled<BallMotionComponent>(hitObject))
	{
		BoardVec2 velocity = pHitMotion->GetVelocity();

		if (LengthOf(velocity) > 0.0f)
		{
			velocity.x *= m_speedMultiplier;
			velocity.x *= m_speedMultiplier;

			pHitMotion->SetBoostedVelocity(velocity, m_speedMultiplier);
		}
	}

	// 爆発範囲内のオブジェクトを探索
	const Transform& gimmickTransform = m_pOwner->GetTransform();
	const float CenterX = gimmickTransform.position[0];
	const float CenterZ = gimmickTransform.position[2];
	const float radiusSquared = m_explosionRadius * m_explosionRadius;

	for(const auto& pObject : objects)
	{
		if (!pObject || !pObject->IsActive())
		{
			continue;
		}

		GameObject& object = *pObject;

		//自身は対象外
		if (&object == m_pOwner)
		{
			continue;
		}

		//対象はプレイヤーと雑魚敵のみ
		const bool isPlayer = HasRole(object, GameRole::Player);
		const bool isEnemy = HasRole(object, GameRole::Enemy);

		if (!isPlayer && !isEnemy)
		{
			continue;
		}

		//ギミックからの距離
		const Transform& objectTransform = object.GetTransform();
		const float offsetX = objectTransform.position[0] - CenterX;
		const float offsetZ = objectTransform.position[2] - CenterZ;
		const float distanceSquared = offsetX * offsetX + offsetZ * offsetZ;

		if (!isfinite(distanceSquared) || distanceSquared > radiusSquared)
		{
			continue;
		}

		// 雑魚敵にダメージを与える
		if (isEnemy)
		{
			auto* pHealth = Enabled<HealthComponent>(object);

			if (pHealth)
			{
				pHealth->ApplyDamage(m_explosionDamage);

				//倒した敵は止めて無効にする
				if (pHealth->IsDead())
				{
					if (auto* pMotion = Enabled<BallMotionComponent>(object))
					{
						pMotion->Stop();
					}

					//爆発で倒した敵を記録する
					m_defeatedEnemies.push_back(&object);

					object.SetActive(false);
					continue;
				}
			}
		}

		//外側に吹き飛ばす
		if (&object == &hitObject)
		{
			continue;
		}

		auto* pMotion = Enabled<BallMotionComponent>(object);

		if (!pMotion)
		{
			continue;
		}

		BoardVec2 direction;
		const float distance = sqrt(distanceSquared);

		if (distance > 0.0001f)
		{
			direction = { offsetX / distance, offsetZ / distance };
		}
		else
		{
			//ほぼ同じ位置なら、反射の法線方向に飛ばす
			direction = reflectionNormal;
		}

		if (LengthOf(direction) < 0.0001f)
		{
			continue;
		}

		//今より遅くならないように、最低でもm_blastSpeedで飛ばす
		float blastSpeed = LengthOf(pMotion->GetVelocity());

		if (blastSpeed < m_blastSpeed)
		{
			blastSpeed = m_blastSpeed;
		}

		pMotion->SetVelocity({ direction.x * blastSpeed, direction.z * blastSpeed });
	}

	// ギミック壁の破壊
	m_pOwner->SetActive(false);
}

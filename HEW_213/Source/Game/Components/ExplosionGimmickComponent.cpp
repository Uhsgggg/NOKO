#include "ExplosionGimmickComponent.h"
#include "Engine/Scene/GameObject.h"

using namespace DirectX;
using namespace std;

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

void ExplosionGimmickComponent::Exlode(
	GameObject& hitObject,
	BoardVec2 reflectionNormal,
	const std::vector<std::unique_ptr<GameObject>>& objects)
{
	if (!m_pOwner ||
		!m_pOwner->IsActive() ||
		!IsEnabled() ||
		m_hasExploded)
	{
		return;
	}

	// TODO：栗本担当
	// 爆発範囲の探索
	// 反射したオブジェクトの加速
	// 周囲のオブジェクトの吹き飛ばし
	// ダメージ処理
	// ギミック壁の破壊

	(void)hitObject;
	(void)reflectionNormal;
	(void)objects;
}

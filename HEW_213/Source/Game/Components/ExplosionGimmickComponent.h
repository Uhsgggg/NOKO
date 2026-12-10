#pragma once

#include "Engine/Scene/Component.h"
#include "Game/Systems/GameTypes.h"

#include <vector>

class ExplosionGimmickComponent : public Component
{
public:
	explicit ExplosionGimmickComponent(GameObject* pOwner);
	const char* GetTypeId() const override
	{
		return "ExplosionGimmick";
	}
	const char* GetTypeName() const override
	{
		return "”š”­ƒMƒ~ƒbƒN";
	}
	std::unique_ptr<Component> Clone(GameObject* pNewOwner) const override;
	// ƒMƒ~ƒbƒN‚É”½Ë‚µ‚½Œã‚ÉŒÄ‚Ño‚·
	void Explode(
		GameObject& hitObject,
		BoardVec2 reflectionNormal,
		const std::vector<std::unique_ptr<GameObject>>& objects);
	bool HasExploded() const
	{
		return m_hasExploded;
	}
	// ”š”­‚Å“|‚µ‚½G‹›“G‚Ìˆê——‚ğæ“¾‚·‚é
	const std::vector<GameObject*>& GetDefeatedEnemies() const
	{
		return m_defeatedEnemies;
	}

#ifdef _DEBUG
	void DrawDebugInspector() override;
#endif

	void Configure(float explosionRadius, float blastSpeed,
		float speedMultiplier, float explosionDamage);
	float GetExplosionRadius() const;
	float GetBlastSpeed() const;
	float GetSpeedMultiplier() const;
	int GetExplosionDamage() const;


	// ”š”­”ÍˆÍ‚Ì•`‰æ
	void DrawExplosionRange() const;

private:
	// ”š”­”ÍˆÍ
	float m_explosionRadius = 4.0f;
	// ”ÍˆÍ‚Ì•¨‘Ì‚ğ”ò‚Î‚·Å’á‘¬“x
	float m_blastSpeed = 30.0f;
	// ”½Ë‚µ‚½•¨‘Ì‚Ì‰Á‘¬”{—¦
	float m_speedMultiplier = 1.5f;
	// G‹›“G‚É—^‚¦‚é”š”­ƒ_ƒ[ƒW
	int m_explosionDamage = 10;
	// Šù‚É”š”­‚µ‚½‚©‚Ç‚¤‚©
	bool m_hasExploded = false;

	//”š”­‚Å“|‚µ‚½G‹›“G
	std::vector<GameObject*> m_defeatedEnemies;
};


#pragma once

#include "Engine/Scene/Component.h"
#include "Game/Systems/GameTypes.h"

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
		return "爆発ギミック";
	}
	std::unique_ptr<Component> Clone(GameObject* pNewOwner) const override;
	// ギミックに反射した後に呼び出す
	void Explode(
		GameObject& hitObject,
		BoardVec2 reflectionNormal,
		const std::vector<std::unique_ptr<GameObject>>& objects);
	bool HasExploded() const
	{
		return m_hasExploded;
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

	// 爆発範囲の描画
	void DrawExplosionRange() const;

private:
	// 爆発範囲
	float m_explosionRadius = 4.0f;
	// 範囲の物体を飛ばす最低速度
	float m_blastSpeed = 30.0f;
	// 反射した物体の加速倍率
	float m_speedMultiplier = 1.5f;
	// 雑魚敵に与える爆発ダメージ
	int m_explosionDamage = 10;
	// 既に爆発したかどうか
	bool m_hasExploded = false;
};


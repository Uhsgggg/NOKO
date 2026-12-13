#pragma once

#include "Engine/Scene/Component.h"
#include "Game/Systems/GameTypes.h"

class BallMotionComponent : public Component
{
public:
	explicit BallMotionComponent(GameObject* owner);
	
	const char* GetTypeId() const override
	{
		return "BallMotion";
	}

	const char* GetTypeName() const override
	{
		return "発射移動";
	}

	std::unique_ptr<Component> Clone(
		GameObject* pNewOwner) const override;

#ifdef _DEBUG
	void DrawDebugInspector() override;
#endif

	void Update(float deltaTime) override;
	void SetVelocity(BoardVec2 velocity);
	BoardVec2 GetVelocity() const;
	bool IsMoving() const;
	void Stop();
	void Configure(float deceleration, float stopSpeed, float maxSpeed);
	float GetDeceleration() const;
	float GetStopSpeed() const;
	float GetMaxSpeed() const;

	// ギミックによる一時的な最高速度の引き上げ
	void SetBoostedVelocity(BoardVec2 velocity, float maxSpeedMultiplier);

private:
	// 現在の速度
	BoardVec2 m_velocity;

	// 最高速度から停止するまでの基準時間（秒）
	float m_maxMoveDuration = 15.0f;
	// この速度以下になると停止する
	float m_stopSpeed = 0.05f;
	// ギミック発動中の一時的な最高速度
	float m_maxSpeed = 200.0f;

	// ギミック発動中の一時的な最高速度
	float m_boostedMaxSpeed = 0.0f;
};
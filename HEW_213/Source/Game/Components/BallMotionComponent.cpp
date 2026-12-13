#include "BallMotionComponent.h"
#include "Engine/Scene/GameObject.h"
#include <cmath>
#ifdef _DEBUG
#include "imgui.h"
using namespace ImGui;
#endif

using namespace std;

//速度はXZ平面のみ。Clone時には設定のみコピーする
BallMotionComponent::BallMotionComponent(GameObject* pOwner) 
	: Component(pOwner)
{
}

void BallMotionComponent::Configure(
	float deceleration, float stopSpeed, float maxSpeed)
{
	//設定が間違っていたら今の設定を残す
	if (!isfinite(deceleration) ||
		!isfinite(stopSpeed) ||
		!isfinite(maxSpeed))
		return;

	if (deceleration <= 0 ||
		stopSpeed < 0 ||
		maxSpeed <= stopSpeed)
		return;

	m_maxMoveDuration = deceleration;
	m_stopSpeed    = stopSpeed;
	m_maxSpeed     = maxSpeed;

	m_boostedMaxSpeed = 0.0f;

	SetVelocity(m_velocity);
}

void BallMotionComponent::SetVelocity(BoardVec2 velocity)
{
	float speed = 
		sqrt(velocity.x * velocity.x +
			 velocity.z * velocity.z);

	if (!isfinite(speed)) return;
	
	if (speed <= m_stopSpeed)
	{
		Stop();
		return;
	}

	// 通常の最高速度と一時的な最高速度を比較する
	const float maxSpeed =
		(m_boostedMaxSpeed > m_maxSpeed)
		? m_boostedMaxSpeed
		: m_maxSpeed;

	if (speed > m_maxSpeed)
	{
		velocity.x = velocity.x / speed * m_maxSpeed;
		velocity.z = velocity.z / speed * m_maxSpeed;
	}

	if (speed <= m_maxSpeed)
	{
		m_boostedMaxSpeed = 0.0f;
	}

	m_velocity = velocity;
}

BoardVec2 BallMotionComponent::GetVelocity() const
{
	return m_velocity;
}

bool BallMotionComponent::IsMoving() const
{
	return m_velocity.x != 0 || m_velocity.z != 0;
}

void BallMotionComponent::Stop()
{
	m_velocity = {};
	m_boostedMaxSpeed = 0.0f;
}

float BallMotionComponent::GetDeceleration() const
{
	return m_maxMoveDuration;
}

float BallMotionComponent::GetStopSpeed() const
{
	return m_stopSpeed;
}

float BallMotionComponent::GetMaxSpeed() const
{
	return m_maxSpeed;
}

void BallMotionComponent::SetBoostedVelocity(
	BoardVec2 velocity, float maxSpeedMultiplier)
{
	if (!isfinite(velocity.x) ||
		!isfinite(velocity.z) ||
		!isfinite(maxSpeedMultiplier) ||
		maxSpeedMultiplier < 1.0f)
	{
		return;
	}

	const float boostedMaxSpeed =
		m_maxSpeed * maxSpeedMultiplier;

	if (!isfinite(boostedMaxSpeed) ||
		!isfinite(velocity.x * velocity.x +
			velocity.z * velocity.z))
	{
		return;
	}

	if (boostedMaxSpeed > m_boostedMaxSpeed)
	{
		m_boostedMaxSpeed = boostedMaxSpeed;
	}

	SetVelocity(velocity);
}

// 位置を決める → 速さだけを小さくする → 停止判定
void BallMotionComponent::Update(float deltaTime)
{
	if (!m_pOwner || !IsMoving() ||
		!isfinite(deltaTime) || deltaTime <= 0) 
		return;

	// ボールを動かす処理
	// 新しい位置＝現在の位置＋速度×経過時間
	Transform& t = m_pOwner->GetTransform();
	t.position[0] += m_velocity.x * deltaTime;
	t.position[2] += m_velocity.z * deltaTime;

	float speed = sqrt(
		m_velocity.x * m_velocity.x +
		m_velocity.z * m_velocity.z);

	const float deceleration = m_maxSpeed / m_maxMoveDuration;

	const float nextSpeed = speed - deceleration * deltaTime;
	if (nextSpeed <= m_stopSpeed)
	{
		Stop();
		return;
	}

	// 向きを変えずに速さだけ減らす
	m_velocity.x = m_velocity.x / speed * nextSpeed;
	m_velocity.z = m_velocity.z / speed * nextSpeed;

	// 通常の最高速度以下まで減速したら解除する
	if (nextSpeed <= m_maxSpeed)
	{
		m_boostedMaxSpeed = 0.0f;
	}
}

unique_ptr<Component> BallMotionComponent::Clone(GameObject* pNewOwner) const
{
	auto pCopy = make_unique<BallMotionComponent>(pNewOwner);
	pCopy->Configure(m_maxMoveDuration, m_stopSpeed, m_maxSpeed);
	pCopy->SetEnabled(IsEnabled());
	return pCopy;
}

#if _DEBUG
void BallMotionComponent::DrawDebugInspector()
{
	float d = m_maxMoveDuration;
	float s = m_stopSpeed;
	float m = m_maxSpeed;
	bool changed = DragFloat("移動時間", &d,  0.1f, 0.01f, 100.0f);
	changed |= DragFloat("停止速度", &s, 0.01f,  0.0f,  10.0f);
	changed |= DragFloat("最高速度", &m,  0.1f,  0.0f, 100.0f);
	if (changed)
	{
		Configure(d, s, m);
	}
	Text("現在の速度: %.2f, %.2f", m_velocity.x, m_velocity.z);
	Text("減速度: 1秒あたりに減らす速さ");
	Text("停止速度: この速度以下になると完全停止");
	Text("最高速度: 移動速度の上限");
}
#endif
#include "Fade.h"
#include "Game/UI/ScopedSpritePass.h"

#include <algorithm>
#include <cmath>

using namespace std;

bool Fade::Initialize()
{
	if (m_texture.GetResource()) return true;

	const unsigned int white = 0xffffffffu;

	return SUCCEEDED(m_texture.Create(
		DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, &white));
}

//========================================
// フェードの更新
//========================================
void Fade::Update()
{
	if (IsFinish()) return;

	// FPSではなく実際の経過時間でフェードを進める
	const float elapsed =
		chrono::duration<float>(
			chrono::steady_clock::now() - m_startTime).count();

	m_time = (max)(0.0f, m_maxTime - elapsed);
}

//========================================
// フェードの描画
//========================================
void Fade::Draw()
{
	const float alpha = GetAlpha();

	if (alpha <= 0.0f ||
		!m_texture.GetResource())
	{
		return;
	}

	const float width = static_cast<float>(GetRenderWidth());
	const float height = static_cast<float>(GetRenderHeight());

	ScopedSpritePass spritePass(width, height);

	if (!spritePass.IsValid()) return;

	// HUDの上から画面全体を黒く覆う
	Sprite::SetTexture(&m_texture);
	Sprite::SetOffset({ width * 0.5f,height * 0.5f });
	Sprite::SetSize({ width, -height });
	Sprite::SetUVPos({ 0.0f,0.0f });
	Sprite::SetUVScale({ 1.0f, 1.0f });
	Sprite::SetColor({ 0.0f,0.0f,0.0f,alpha });

	Sprite::Draw();
}

//========================================
// フェードの設定
//========================================
void Fade::SetFade(float time, bool isIn)
{
	m_maxTime = isfinite(time) 
		? (max)(0.0f, time) 
		: 0.0f;

	Start(isIn);
}

//========================================
// フェード開始
//========================================
void Fade::Start(bool isIn)
{
	m_isFadeIn = isIn;
	m_time = m_maxTime;

	m_startTime = chrono::steady_clock::now();
}

bool Fade::IsFinish() const
{
	return m_time <= 0.0f;
}

bool Fade::IsFadeIn() const
{
	return m_isFadeIn;
}

bool Fade::IsFadeOut() const
{
	return !m_isFadeIn;
}

float Fade::GetRate() const
{
	if (m_maxTime == 0.0f) return 0.0f;

	return m_time / m_maxTime;
}

float Fade::GetAlpha() const
{
	return IsFadeIn()
		? GetRate()
		: 1.0f - GetRate();
}

#pragma once

#include "Engine/Graphics/DirectX/Texture.h"
#include <chrono>

class Fade
{
public:
	Fade() = default;

	Fade(const Fade&) = delete;
	Fade& operator=(const Fade&) = delete;
	
	bool Initialize();

	void Update();
	void Draw();

	void SetFade(float time, bool isIn);
	void Start(bool isIn);
	
	bool IsFinish() const;
	bool IsFadeIn() const;
	bool IsFadeOut() const;

	float GetRate() const;
	float GetAlpha() const;

private:
	// 1ピクセルの白色テクスチャを黒色で描画する
	Texture m_texture;

	bool m_isFadeIn = true;

	float m_time = 0.0f;
	float m_maxTime = 0.0f;

	// フェードを開始した時刻
	std::chrono::steady_clock::time_point m_startTime{};

};
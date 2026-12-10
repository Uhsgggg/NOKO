#include "Fade.h"


Fade::Fade()
	:m_isFadeIn(false),
	m_time(0.0f),
	m_maxTime(1.0f)
{
}

Fade::~Fade()
{
}

//更新処理
void Fade::Update()
{
	//フェードが終了していたら、以降は処理しない
	if (m_time <= 0.0f)
	{
		return;
	}
	//タイマーのカウントダウン
	m_time -= 1.0f / 60.0f;
	if (m_time < 0.0f)
	{
		m_time = 0.0f;
	}
}

//描画処理
void Fade::Draw()
{
	//フェードの種類に応じて処理
	if (IsFadeIn())
	{
		DrawFadeIn(GetAlpha());
	}
	else if (IsFadeOut())
	{
		DrawFadeOut(GetAlpha());
	}
}

//フェードの初期化設定
void Fade::SetFade(float time, bool isIn)
{
	m_isFadeIn = isIn;
	m_time = time;
	m_maxTime = time;
}

//設定内容のまま再スタート
void Fade::Start(bool isIn)
{
	m_isFadeIn = isIn;
	m_time = m_maxTime;
}

//フェード終了判定
bool Fade::IsFinish()
{
	return m_time <= 0.0f;
}

//フェードイン判定
bool Fade::IsFadeIn()
{
	return m_isFadeIn;
}

//フェードアウト判定
bool Fade::IsFadeOut()
{
	return !m_isFadeIn;
}

float Fade::GetRate()
{
	if (m_maxTime == 0.0f) return 0.0f;//0除算回避
	return m_time / m_maxTime;

}

//フェードの透明度を取得
float Fade::GetAlpha()
{
	float alpha = GetRate();

	//フェードアウトの時だけ開始時点で0,終了時点で1(Rateと逆の関係)
	if (IsFadeOut())
		alpha = 1.0f - alpha;
	return alpha;
}

void Fade::DrawFadeIn(float alpha)
{
}

void Fade::DrawFadeOut(float alpha)
{
}

#pragma once

class Fade
{
private:

	bool m_isFadeIn;   //フェードイン中かどうか
	float m_time;       //現在のフェードの経過時間
	float m_maxTime;    //フェードの最大時間
public:
	Fade();
	virtual ~Fade();
	void Update();
	void Draw();
	void SetFade(float time, bool isIn);
	void Start(bool isIn);
	bool IsFinish();
	bool IsFadeIn();
	bool IsFadeOut();
	float GetRate();
	float GetAlpha();
protected:
	virtual void DrawFadeIn(float alpha);
	virtual void DrawFadeOut(float alpha);


};
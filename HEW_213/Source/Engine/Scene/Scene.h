#ifndef __SCENE_H__
#define __SCENE_H__
#include"Fade.h"

class Scene
{
protected:
	Fade* m_pFade; //フェード処理クラス
	int m_next; //切り替え先のシーン
public:
	void RootUpdate();
	void RootDraw();

	Scene();
	virtual ~Scene();
	virtual void Update() = 0;
	virtual void Draw() = 0;

	virtual void OnResize(unsigned int width, unsigned int height);
public:
	void SetFade(Fade* fade);
	void SetNext(int next);
	int NextScene();
	virtual bool ChangeScene();
};

#endif // __SCENE_H__
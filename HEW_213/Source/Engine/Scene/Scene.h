#ifndef __SCENE_H__
#define __SCENE_H__
#include"Fade.h"
#include <Effekseer.h>
#include <EffekseerRendererDX11.h>

class Scene
{
protected:
	Fade* m_pFade; //�t�F�[�h�����N���X
	int m_next; //�؂�ւ���̃V�[��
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

private:
	void InitEffekseer();
	void UpdatePlayerTrail();
	void StopPlayerTrail(bool instant);
};

#endif // __SCENE_H__
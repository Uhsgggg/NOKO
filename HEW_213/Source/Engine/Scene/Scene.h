#ifndef __SCENE_H__
#define __SCENE_H__
#include"Fade.h"
#include <Effekseer.h>
#include <EffekseerRendererDX11.h>

class Scene
{
public:
	virtual ~Scene() = default;

	void RootUpdate();
	void RootDraw();

	virtual void Update() = 0;
	virtual void Draw() = 0;

	virtual void OnResize(unsigned int width, unsigned int height);
};

#endif // __SCENE_H__
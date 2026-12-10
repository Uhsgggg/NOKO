#pragma once
#include "Engine/Scene/Scene.h"
#include "Engine/Graphics/DirectX/Texture.h"

class SceneTitle : public Scene
{
private:
	Texture* m_pLogo; //タイトル画面に表示する画像
public:
	SceneTitle();
	~SceneTitle();
	void Update()final;
	void Draw() final;
};
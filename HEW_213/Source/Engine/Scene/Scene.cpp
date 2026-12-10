#include "Scene.h"

Scene::Scene()
	: m_pFade(nullptr),
	m_next(-1)
{
}
Scene::~Scene()
{
	m_pFade = nullptr;
}

void Scene::RootUpdate()
{
	Update();
}
void Scene::RootDraw()
{
	Draw();
}

void Scene::OnResize(unsigned int width, unsigned int height)
{
}

void Scene::SetFade(Fade* fade)
{
	m_pFade = fade;
}

void Scene::SetNext(int next)
{
	m_next = next;
	//切り替え先が発生した際にフェードも実行
	if (m_pFade)
	{
		m_pFade->Start(false);
	}
}

int Scene::NextScene()
{
	return m_next;
}

bool Scene::ChangeScene()
{
	if (m_pFade)
	{
		return m_pFade->IsFinish() && m_pFade->IsFadeOut();
	}
	else
	{
		return false;
	}
}

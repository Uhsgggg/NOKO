#include "Main.h"
#include "Defines.h"
#include <memory>
#include <cmath>

#ifdef _DEBUG
#include "Engine/Debug/DebugEditor.h"
#endif

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/Geometory.h"
#include "Engine/Graphics/Sprite.h"
#include "Engine/Input/Input.h"

#include "Game/Rendering/SilhouetteOutlineRenderer.h"
#include "Game/Scenes/SceneGame.h"
#include "SceneTitle.h"

//--- グローバル変数
Scene* g_pScene = nullptr;
Fade* g_pFade;//フェード

HRESULT Init(HWND hWnd, UINT width, UINT height)
{
	HRESULT hr;
	// DirectX初期化
	hr = InitDirectX(hWnd, width, height, false);
	if (FAILED(hr)) { return hr; }

#ifdef _DEBUG
	if (!DebugEditor::Initialize(hWnd)) return E_FAIL;
#endif

	// 他機能初期化
	Geometory::Init();
	Sprite::Init();
	InitInput();
	ShaderList::Init();
	SilhouetteOutlineRenderer::Initialize();

	// シーン作成
	g_pScene = new SceneGame();
	g_pScene->OnResize(width, height);
	g_pScene->SetFade(g_pFade);
	//フェード作成
	g_pFade = new Fade();
	g_pFade->SetFade(1.0f, true);
	g_pScene = new SceneTitle();
	g_pScene->SetFade(g_pFade);
	g_pScene->OnResize(width, height);
	

	return hr;
}

void Uninit()
{
	if (g_pFade) delete g_pFade;
	if (g_pScene) delete g_pScene;

#ifdef _DEBUG
	DebugEditor::Shutdown();
#endif

	SilhouetteOutlineRenderer::Shutdown();
	ShaderList::Uninit();
	UninitInput();
	Sprite::Uninit();
	Geometory::Uninit();
	UninitDirectX();
}

void Update()
{
	UpdateInput();
	g_pScene->RootUpdate();

	if (g_pFade)
	{
		g_pFade->Update();
	}
	//シーン切り替えが発生していなければ以降の処理は行わない
	if (!g_pScene->ChangeScene())
	{
		return;
	}
	//次のシーンの情報を取得
	int scene = g_pScene->NextScene();
	//現在のシーンを削除
	delete g_pScene;
	//シーンの切り替え
	switch (scene)
	{
	case 0:
		g_pScene = new SceneTitle();
		break;
	case 1:
		g_pScene = new SceneGame();
		break;

	}
	g_pFade->Start(true);
	g_pScene->SetFade(g_pFade);
}

void Draw()
{
	// DirectX11の描画開始
	BeginDrawDirectX();

#ifdef _DEBUG
	// ImGuiのフレームを開始
	DebugEditor::BeginFrame();
#endif

	// ゲームシーンを描画
	if (g_pScene)
	{
		g_pScene->RootDraw();
	}

	//==================================================
	// ImGui : Debug Panel
	//==================================================
#ifdef _DEBUG
	// ImGuiの描画を確定して出力
	DebugEditor::Render();
#endif
	// DirectX11の描画終了
	EndDrawDirectX();
}

HRESULT ResizeGame(UINT width, UINT height)
{
	if (width == 0 || height == 0) return S_FALSE;

	HRESULT hr = ResizeDirectX(width, height);

	if (FAILED(hr)) return hr;

	SilhouetteOutlineRenderer::Resize(width, height);

	if (g_pScene)
	{

		g_pScene->OnResize(width, height);
	}

	return S_OK;
}
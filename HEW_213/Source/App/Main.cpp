#include "Main.h"
#include "Defines.h"
#include <memory>
#include <cmath>


#ifdef _DEBUG
#include "Engine/Debug/DebugEditor.h"
#endif

#include "Engine/Audio/AudioManager.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/Geometory.h"
#include "Engine/Graphics/Sprite.h"
#include "Engine/Input/Input.h"

#include "Game/Rendering/SilhouetteOutlineRenderer.h"
#include "Game/Scenes/SceneGame.h"

using namespace std;

//--- グローバル変数
unique_ptr<Scene> g_pScene;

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

	// サウンドの初期化
	if (!AudioManager::Initialize())
	{
		OutputDebugStringA(
			"AudioManager initialization failed.\n"
		);
	}

	// シーン作成
	g_pScene = make_unique<SceneGame>();
	g_pScene->OnResize(width, height);

	return hr;
}

void Uninit()
{
	// DirectXを終了する前にシーンを解放する
	g_pScene.reset();

	// サウンドの終了処理
	AudioManager::Shutdown();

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

	// サウンドの更新
	AudioManager::Update();

	if (g_pScene)
	{
		g_pScene->RootUpdate();
	}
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
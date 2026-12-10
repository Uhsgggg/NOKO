//========================================//
// 
// SceneGame.cpp
// 
// DebugEditorから命令を受け取って、
// SceneEditActionsへ渡す。
// 実行結果だけ受け取る。
// 
//========================================//
#include "SceneGame.h"

#include "App/Defines.h"
#include "Engine/Input/Input.h"
#include "ThirdParty/nlohmann/json.hpp"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/Geometory.h"

#include "Engine/Camera/CameraDebug.h"
#include "Engine/Camera/CameraPlay.h"

#include "Game/Serialization/SceneSerializer.h"

#include "Game/Objects/Ground.h"
#include "Game/Objects/Goal.h"
#include "Game/Objects/PrimitiveObject.h"
#include "Game/Objects/FbxObject.h"

#include "Game/Components/BallMotionComponent.h"
#include "Game/Components/ColliderComponent.h"
#include "Game/Components/HealthComponent.h"
#include "Game/Components/MoveComponent.h"
#include "Game/Components/PlayerInputComponent.h"
#include "Game/Components/PlayerLaunchComponent.h"
#include "Game/Components/ReflectionCounterComponent.h"
#include "Game/Components/ExplosionGimmickComponent.h"

#include "Game/Rendering/SilhouetteOutlineRenderer.h"

#include "Game/Systems/DamageFormula.h"

#include "Game/UI/HudPresenter.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#ifdef _DEBUG
#include "Engine/Debug/DebugEditor.h"
#include "imgui.h"
#include "Engine/Scene/SceneRayPicker.h"
#include "Game/Editor/SceneEditActions.h"
using namespace ImGui;
#endif

using namespace DirectX;
using namespace std;

// namespace はこのcppファイルの中だけで使用する関数をまとめる仕組み
namespace
{
	// ステージの保存先
	const char* const kStageFilePath =
		"Assets/Stages/Stage01.json";

	// プロトタイプの仮仕様。企画確定後に変更するところ
	constexpr int kShots = 10;
	constexpr int kWaveInterval = 3;
	constexpr float kBaseDamage = 3.0f;
	constexpr float kMultiplier = 0.5f;
}




//========================================
// コンストラクタ
//========================================
SceneGame::SceneGame()
	: m_pCamera(nullptr)
	, m_pPlayCamera(nullptr)
	, m_showDebugGrid(true)
{
	//========================================
	// Groundを生成
	//========================================
	unique_ptr<Ground> pGround(new Ground());

	pGround->SetPos(0.0f, 0.0f, 0.0f);
	pGround->SetScale(3.0f, 0.4f, 3.0f);

	// 現在のTransformを初期状態として保存
	pGround->SaveInitialTransform();

	// GameObjectの配列に追加
	m_objects.push_back(move(pGround));


	//========================================
	// Goalを生成する
	//========================================
	unique_ptr<Goal> pGoal(new Goal());

	pGoal->SetPos(0.0f, 1.0f, 0.0f);
	pGoal->SetScale(0.5f, 0.5f, 0.5f);

	pGoal->SaveInitialTransform();

	m_objects.push_back(move(pGoal));


	//========================================
	// カメラ
	//========================================
	// 編集用カメラはDebugのみ
#ifdef _DEBUG
	m_pCamera.reset(new CameraDebug());
#endif

	// Play用カメラはDebug・Release共通
	m_pPlayCamera.reset(new CameraPlay());

	InitEffekseer();

	LoadGameplayStage();
	if (!m_hudRenderer.Initialize())
	{
		MessageBoxA(nullptr,
			"HUD texture creation failed.",
			"HUD Error", MB_OK | MB_ICONERROR);
	}

	//========================================
	// 保存済みステージを自動読み込み
	//========================================
	// Stage01.jsonが存在するか確認
	DWORD attributes = GetFileAttributesA(
		kStageFilePath
	);

	// ファイルが存在する場合だけ読み込む
	if (attributes != INVALID_FILE_ATTRIBUTES)
	{
		string error;

		if (!SceneSerializer::Load(
			kStageFilePath,
			m_objects,
			*m_pPlayCamera,
			error))
		{
			// 読み込みに失敗した場合だけ通知
			MessageBoxA(
				nullptr,
				error.c_str(),
				"Stage Load Error",
				MB_OK | MB_ICONERROR
			);
		}
	}

#ifndef _DEBUG
	ResetGamePlay();
#endif
}




//========================================
// デストラクタ
//========================================
SceneGame::~SceneGame() = default;

//========================================
// エフェクシアの初期化
//========================================
void SceneGame::InitEffekseer()
{
	m_efkManager = Effekseer::Manager::Create(2000);

	m_efkRenderer = EffekseerRendererDX11::Renderer::Create(GetDevice(), GetContext(), 2000);
	if (m_efkRenderer == nullptr)
	{
		return;
	}

	m_efkManager->SetSpriteRenderer(m_efkRenderer->CreateSpriteRenderer());
	m_efkManager->SetRibbonRenderer(m_efkRenderer->CreateRibbonRenderer());
	m_efkManager->SetRingRenderer(m_efkRenderer->CreateRingRenderer());
	m_efkManager->SetTrackRenderer(m_efkRenderer->CreateTrackRenderer());
	m_efkManager->SetModelRenderer(m_efkRenderer->CreateModelRenderer());

	m_efkManager->SetTextureLoader(m_efkRenderer->CreateTextureLoader());
	m_efkManager->SetModelLoader(m_efkRenderer->CreateModelLoader());
	m_efkManager->SetMaterialLoader(m_efkRenderer->CreateMaterialLoader());
	m_efkManager->SetCurveLoader(Effekseer::MakeRefPtr<Effekseer::CurveLoader>());

	m_efkManager->SetCoordinateSystem(Effekseer::CoordinateSystem::LH);

	m_hitEffect       = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/HitEfc.efkefc", 0.3f);
	m_chargeEffect    = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/PlayerCharge.efkefc", 0.45f);
	m_shotEffect      = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/PlayerShot.efkefc", 0.45f);
	m_ExplosionEffect = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/ExplosionEffect.efkefc", 0.5f);
	m_EnemyDeadEffect = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/EnemyDeadEffect.efkefc", 0.5f);
	m_BossDeadEffect = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/BossDeadEffect.efkefc", 0.6f);
}

//========================================
// 更新処理
//========================================
void SceneGame::Update()
{
	// 更新で進める時間
	const float deltaTime = 1.0f / FPS;

	// ゲームを更新するかどうか
	bool shouldUpdateGame = true;

#ifdef _DEBUG
	//========================================
	// F1でモード切り替え
	//========================================
	if (IsKeyTrigger(VK_F1))
	{
		if (m_isEditMode)
		{
			// Edit -> Play
			EnterPlayMode();
		}
		else
		{
			// Play -> Edit
			ExitPlayMode();
		}
	}

	if (!m_isEditMode && IsKeyTrigger(VK_F2))
	{
		m_showDebugMonitor = !m_showDebugMonitor;
	}

	// Edit Mode中はゲームを更新しない
	shouldUpdateGame = !m_isEditMode;
	UpdateColliderDebug();
#endif

	//========================================
	// ゲームの更新処理
	//========================================
	if (shouldUpdateGame)
	{
		
		if (IsKeyTrigger('R'))
		{
#ifdef _DEBUG
			ExitPlayMode();
			EnterPlayMode();
			m_damageDebugStats.clear();
			//m_motionDebugStats.clear();
#else
			if (LoadGameplayStage())
			{
				ResetGamePlay();
			}
#endif
		}
		//ゲームクリアでタイトルへ
	    if (m_result == 1 && IsKeyTrigger(VK_RETURN))
		{
				SetNext(0); //0はタイトル画面
		}
		//ゲームオーバーで再挑戦(一応スペースキーでタイトルへ遷移可能)
		else if (m_result == 2)
		{
			if (IsKeyTrigger(VK_RETURN))
			{
				ExitPlayMode();
				EnterPlayMode();
				m_damageDebugStats.clear();
#ifdef DEBUG
				SetNext(1);
#endif
			}
			else if (IsKeyTrigger(VK_SPACE))
			{
				SetNext(0); //0はタイトル画面
			}
		}
		// プレイ中のみゲーム更新
		else
		{
			UpdateGameplay(deltaTime);
		}
		// ダメージ表示の経過時間を更新する。
		m_damagePopups.Update(deltaTime);

		// ゲームの更新処理
		UpdateGameplay(deltaTime);

		if (m_efkManager != nullptr)
		{
			m_efkManager->Update();
		}
	}

	// 通常のGameObject::Update()はComponentだけを更新する
	// ボーンアニメーションの再生時間は、Play中にここで1回だけ進める
	for (auto& object : m_objects)
	{
		if (!object || !object->IsActive()) continue;

		FbxObject* fbx = dynamic_cast<FbxObject*>(object.get());
		if (fbx)
		{
			fbx->UpdateAnimation(deltaTime);
		}
	}
	

	//========================================
	// カメラ更新
	//========================================
#ifdef _DEBUG
	if (m_isEditMode)
	{
		// Edit Modeでは自由操作カメラ
		m_pCamera->Update();
	}
	else
	{
		// Play Modeでは固定カメラ
		m_pPlayCamera->Update();
	}
#else
	// Releaseでは常にPlay専用カメラ
	m_pPlayCamera->Update();
#endif
}




//========================================
// 描画処理
//========================================
void SceneGame::Draw()
{
	//========================================
	// ライティング設定
	//========================================

	// ワールド共通のライト色と方向を設定する
	ShaderList::SetLight(
		m_worldLightColor,
		m_worldLightDirection
	);

	//========================================
	// 使用するカメラを決定
	//========================================
	// 基本的にはPlay用カメラを使用
	Camera* pRenderCamera = m_pPlayCamera.get();

#ifdef _DEBUG
	if (m_isEditMode)
	{
		pRenderCamera = m_pCamera.get();
	}
#endif

	//========================================
	// トゥーン用の点光源を描画カメラへ追従させる
	//========================================
	
	// 平行光源は従来どおりSetLight()で設定されているため、
	// 点光源をOFFにすると旧トゥーン描画へ戻る
	XMFLOAT3 toonLightPosition = m_lightPosition;
	bool followCamera = true;

#ifdef _DEBUG
	// Edit Modeでは編集カメラ、Play Modeではプレイカメラを使用する
	followCamera = m_lightFollowsEditorCamera;
#endif

	if (followCamera)
	{
		const XMFLOAT3 cameraPosition = pRenderCamera->GetPos();
		const XMFLOAT3 cameraLook = pRenderCamera->GetLook();

		// カメラが見ている前方向を求める
		XMVECTOR forward = XMVectorSubtract(
			XMLoadFloat3(&cameraLook),
			XMLoadFloat3(&cameraPosition)
		);

		if (XMVectorGetX(XMVector3LengthSq(forward)) > 0.000001f)
		{
			forward = XMVector3Normalize(forward);
		}
		else
		{
			forward = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
		}

		// カメラ前方へ少しずらし、回転時にも光源位置が変化するようにする
		const XMVECTOR position = XMVectorAdd(
			XMLoadFloat3(&cameraPosition),
			XMVectorScale(forward, m_cameraLightForwardOffset)
		);
		XMStoreFloat3(&toonLightPosition, position);
	}

	// 全ライティングシェーダーに点光源情報を送る
	ShaderList::SetWorldPointLight(toonLightPosition, m_useWorldPointLight);

	// SpecularやFogが使用するカメラ位置を送る
	ShaderList::SetCameraPos(pRenderCamera->GetPos());

	//========================================
	// カメラ行列の設定
	//========================================
	const XMFLOAT4X4 view =
		pRenderCamera->GetViewMatrix();
	const XMFLOAT4X4 projection =
		pRenderCamera->GetProjectionMatrix();

	Geometory::SetView(view);
	Geometory::SetProjection(projection);

	// FBXオブジェクトにもカメラ行列を設定
	FbxObject::SetCameraMatrices(view, projection);

	//========================================
	// すべてのGameOjbectを描画
	//========================================
	for (auto& pObject : m_objects)
	{
		if (pObject && pObject->IsActive())
		{
			pObject->Draw();
		}
	}

	//========================================
	// シルエットアウトライン一括描画
	//========================================
	// 輪郭を描くFBXの一覧
	vector<const FbxObject*> outlineObjects;

	// メモリの再確保を減らす
	outlineObjects.reserve(m_objects.size());

	// すべてのゲームオブジェクトを確認
	for (const auto& pObject : m_objects)
	{
		// 無効なオブジェクトを除外
		if (!pObject || !pObject->IsActive()) continue;

		// FBXオブジェクトなら取得
		const FbxObject* pFbx =
			dynamic_cast<const FbxObject*>(
				pObject.get()
				);

		if (!pFbx) continue;

		// 輪郭線が無効なモデルを除外
		if (!pFbx->IsOutlineEnabled()) continue;

		// 一括描画する対象として登録
		outlineObjects.push_back(pFbx);
	}

	// すべてのモデルの輪郭をまとめて描画
	SilhouetteOutlineRenderer::DrawBatch(outlineObjects);

	//========================================
	// エフェクトを描画
	//========================================
	if (m_efkRenderer != nullptr)
	{
		//ゲームのカメラと同じ見え方にする
		auto toEfk = [](const XMFLOAT4X4& m)
			{
				Effekseer::Matrix44 r;
				for (int i = 0; i < 4; ++i)
					for (int j = 0; j < 4; ++j)
						r.Values[i][j] = m.m[i][j];
				return r;
			};

		const XMFLOAT3 camPos = pRenderCamera->GetPos();
		Effekseer::Manager::LayerParameter layer;
		layer.ViewerPosition = Effekseer::Vector3D(camPos.x, camPos.y, camPos.z);
		m_efkManager->SetLayerParameter(0, layer);

		m_efkRenderer->SetProjectionMatrix(toEfk(pRenderCamera->GetProjectionMatrix(false)));
		m_efkRenderer->SetCameraMatrix(toEfk(pRenderCamera->GetViewMatrix(false)));

		m_efkRenderer->BeginRendering();

		Effekseer::Manager::DrawParameter drawParameter;
		drawParameter.ZNear = 0.0f;
		drawParameter.ZFar = 1.0f;
		drawParameter.ViewProjectionMatrix = m_efkRenderer->GetCameraProjectionMatrix();
		m_efkManager->Draw(drawParameter);

		m_efkRenderer->EndRendering();
	}

	//========================================
	// Edit Modeでのみグリッドを描画
	//========================================
	
	// リリースとデバッグ関係なく表示する
	DrawExplosionRanges();
#ifdef _DEBUG
	if (m_isEditMode && m_showDebugGrid)
	{
		DrawDebugGrid();
	}
#endif

#ifdef _DEBUG
	// モードに関係なく表示する
	DrawColliderDebug();
	DrawColliderDebugPanel();
	DrawLightingDebugPanel();
	DrawShaderBindingDebugPanel();
	if (m_isEditMode)
	{
		DrawEditor();
	}
	else
	{
		DrawGameplayHUD();
		DrawDamageMonitor();
		DrawMotionMonitor();
	}
#else
	DrawGameplayHUD();
#endif
}




#ifdef _DEBUG
//========================================
// Edit Modeのエディタ処理
//========================================
void SceneGame::DrawEditor()
{
	//========================================
	// 3D画面内でのオブジェクト選択
	//========================================
	float mouseX = 0.0f;
	float mouseY = 0.0f;
	float viewportWidth = 0.0f;
	float viewportHeight = 0.0f;

	// 3D画面が左クリックされたか確認
	if (DebugEditor::TryGetSceneClick(
		mouseX,
		mouseY,
		viewportWidth,
		viewportHeight))
	{
		// Raycastでオブジェクトを探す
		int selectedIndex = SceneRayPicker::Pick(
			m_objects,
			*m_pCamera,
			mouseX,
			mouseY,
			viewportWidth,
			viewportHeight
		);

		// オブジェクトに当たった場合だけ選択
		if (selectedIndex >= 0)
		{
			DebugEditor::SetSelectedObjectIndex(
				selectedIndex
			);
		}
	}

	//========================================
	// UIから命令を受け取る
	//========================================
	EditorCommand command =
		DebugEditor::DrawScene(
			m_objects,
			m_showDebugGrid
		);

	//========================================
	// 命令を実行する
	//========================================
	SceneEditResult result =
		SceneEditActions::Execute(
			command,
			m_objects,
			*m_pPlayCamera,
			kStageFilePath
		);

	//========================================
	// 実行結果を反映する
	//========================================
	if (result.selectionChanged)
	{
		DebugEditor::SetSelectedObjectIndex(
			result.selectedIndex
		);
	}

	//========================================
	// エラーがあれば表示
	//========================================
	if (!result.error.empty())
	{
		MessageBoxA(
			nullptr,
			result.error.c_str(),
			"Scene Editor Error",
			MB_OK | MB_ICONERROR
		);
	}

	//========================================
	// Playカメラ設定
	//========================================
	DebugEditor::DrawPlayCamera(*m_pPlayCamera, *m_pCamera);
}
#endif




#ifdef _DEBUG
void SceneGame::UpdateColliderDebug()
{
	for (auto& pObject : m_objects)
	{
		if (!pObject) continue;
		auto* pCollider = pObject->GetComponent<ColliderComponent>();
		if (pCollider)
		{
			pCollider->UpdateDebugHit();
		}
	}
}
#endif




#ifdef _DEBUG
void SceneGame::DrawLightingDebugPanel()
{
	if (!GetCurrentContext()) return;

	SetNextWindowBgAlpha(0.85f);

	float centerX = GetIO().DisplaySize.x * 0.5f;
	SetNextWindowPos(ImVec2(centerX, 12.0f),
		ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.0f));

	//========================================
	// 全FBXモデルの描画・ライト設定
	//========================================
	if (Begin("Light Settings"))
	{
		// 全体で選択できるシェーダーの一覧
		const ShaderList::PSKind shaderModes[] =
		{
			ShaderList::PS_TOON,
			ShaderList::PS_LAMBERT,
			ShaderList::PS_SPECULAR,
			ShaderList::PS_FOG
		};

		// 現在のシェーダーの選択番号
		int selectedMode = 0;

		// 実際の設定値から選択番号を取得する
		for (int i = 0; i < 4; ++i)
		{
			if (shaderModes[i] == ShaderList::GetGlobalModelShader())
			{
				selectedMode = i;
				break;
			}
		}

		// 全FBXモデルのシェーダーを一括変更する
		if (Combo("Global FBX Shader", &selectedMode,
			"Toon\0Lambert\0Specular\0Fog\0"))
		{
			ShaderList::SetGlobalModelShader(
				shaderModes[selectedMode]);
		}

		// ノーマルマップの有効状態を取得する
		bool normalMapsEnabled = ShaderList::IsNormalMapEnabled();

		// ノーマルマップの使用を切り替える
		if (Checkbox("Use Normal Maps", &normalMapsEnabled))
		{
			ShaderList::SetNormalMapEnabled(normalMapsEnabled);
		}

		Separator();

		// 共通ライトの色を編集する
		ColorEdit3("Light Color", &m_worldLightColor.x);

		// 点光源の有効・無効を切り替える
		Checkbox("Use World Point Light", &m_useWorldPointLight);

		if (m_useWorldPointLight)
		{
			// カメラにライトを追従させる
			Checkbox("Follow Active Camera", &m_lightFollowsEditorCamera);

			if (m_lightFollowsEditorCamera)
			{
				// カメラ前方への移動量
				DragFloat(
					"Forward Offset",
					&m_cameraLightForwardOffset,
					0.05f, 0.0f, 20.0f
				);

				TextUnformatted(
					"Edit: editor camera\nPlay: play camera"
				);
			}
			else
			{
				// ライトのワールド座標を手動で変更する
				DragFloat3(
					"Light Position",
					&m_lightPosition.x,
					0.05f
				);
			}
		}
		else
		{
			// 平行光源の方向を変更する
			DragFloat3(
				"Directional Light",
				&m_worldLightDirection.x,
				0.02f
			);
		}

		TextUnformatted(
			"Lighting applies to FBX models,\nnot UI or debug lines."
		);
	}
	End();
}
#endif




#ifdef _DEBUG
void SceneGame::DrawColliderDebugPanel()
{
	if (!GetCurrentContext()) return;

	SetNextWindowBgAlpha(0.85f);

	float centerX = GetIO().DisplaySize.x * 0.5f;
	SetNextWindowPos(ImVec2(centerX, 12.0f),
		ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.0f));

	if (Begin("Collider Debug", nullptr,
		ImGuiWindowFlags_AlwaysAutoResize))
	{
		Checkbox("Show Colliders", &m_bShowColliders);
		TextColored(ImVec4(0.1f, 0.65f, 1.0f, 1.0f), "Player");
		SameLine();
		TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "Enemy");
		SameLine();
		TextColored(ImVec4(0.8f, 0.5f, 1.0f, 1.0f), "Boss");
		SameLine();
		TextColored(ImVec4(1.0f, 0.85f, 0.15f, 1.0f), "Wall");
		TextUnformatted("White = Hit (9 frames)");
	}
	End();
}
#endif




#ifdef _DEBUG
void SceneGame::DrawColliderDebug()
{
	if (!m_bShowColliders) return;

	// 深度とブレンドの元の設定を保存しておく
	ID3D11DepthStencilState* pDepth = nullptr;
	UINT stencil = 0;
	ID3D11BlendState* pBlend = nullptr;
	FLOAT blendFactor[4] = {};
	UINT sampleMask = 0;
	GetContext()->OMGetDepthStencilState(&pDepth, &stencil);
	GetContext()->OMGetBlendState(&pBlend, blendFactor, &sampleMask);

	// モデルに隠れず、半透明で線を描く。
	SetDepthTest(false);
	SetBlendMode(BLEND_ALPHA);

	for (auto& pObject : m_objects)
	{
		if (!pObject || !pObject->IsActive()) continue;

		auto* pCollider = pObject->GetComponent<ColliderComponent>();
		if (pCollider)
		{
			pCollider->DrawDebug();
		}
	}

	// 後から描くHUDなどに影響させない。
	GetContext()->OMSetDepthStencilState(pDepth, stencil);
	GetContext()->OMSetBlendState(pBlend, blendFactor, sampleMask);
	if (pDepth)
	{
		pDepth->Release();
	}
	if (pBlend)
	{
		pBlend->Release();
	}
}
#endif




#ifdef _DEBUG
void SceneGame::DrawShaderBindingDebugPanel()
{
	if (!GetCurrentContext()) return;

	SetNextWindowBgAlpha(0.85f);

	float centerX = GetIO().DisplaySize.x * 0.5f;
	SetNextWindowPos(ImVec2(centerX, 12.0f),
		ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.0f));

	//========================================
	// GPUの定数バッファ接続状態を確認する
	//========================================
	if (Begin("Shader Binding Monitor"))
	{
		// DirectX11のデバイスコンテキストを取得する
		ID3D11DeviceContext* context = GetContext();

		if (context)
		{
			// 定数バッファのスロット数
			constexpr UINT slotCount =
				D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT;

			// VSとPSのバッファを受け取る配列
			ID3D11Buffer* vsBuffers[slotCount] = {};
			ID3D11Buffer* psBuffers[slotCount] = {};

			// 現在GPUに接続されているバッファを取得する
			context->VSGetConstantBuffers(
				0, slotCount, vsBuffers
			);

			context->PSGetConstantBuffers(
				0, slotCount, psBuffers
			);

			// 頂点シェーダーの定数バッファを表示する
			if (CollapsingHeader(
				"Vertex Shader",
				ImGuiTreeNodeFlags_DefaultOpen))
			{
				for (UINT i = 0; i < slotCount; ++i)
				{
					if (vsBuffers[i])
					{
						D3D11_BUFFER_DESC desc = {};
						vsBuffers[i]->GetDesc(&desc);

						Text(
							"b%u : Bound (%u bytes)",
							i, desc.ByteWidth
						);
					}
					else
					{
						TextDisabled(
							"b%u : Empty", i
						);
					}
				}
			}

			// ピクセルシェーダーの定数バッファを表示する
			if (CollapsingHeader(
				"Pixel Shader",
				ImGuiTreeNodeFlags_DefaultOpen))
			{
				for (UINT i = 0; i < slotCount; ++i)
				{
					if (psBuffers[i])
					{
						D3D11_BUFFER_DESC desc = {};
						psBuffers[i]->GetDesc(&desc);

						Text(
							"b%u : Bound (%u bytes)",
							i, desc.ByteWidth
						);
					}
					else
					{
						TextDisabled(
							"b%u : Empty", i
						);
					}
				}
			}

			// GetConstantBuffersで取得した参照を解放する
			for (UINT i = 0; i < slotCount; ++i)
			{
				if (vsBuffers[i])
				{
					vsBuffers[i]->Release();
				}

				if (psBuffers[i])
				{
					psBuffers[i]->Release();
				}
			}
		}
	}
	End();
}
#endif




void SceneGame::OnResize(unsigned int width, unsigned int height)
{
	if (width == 0 || height == 0) return;

	// 新しい画面の縦横比
	const float aspect =
		static_cast<float>(width) /
		static_cast<float>(height);

	//========================================
	// Edit用カメラ
	//========================================
	if (m_pCamera)
	{
		m_pCamera->SetAspectRatio(aspect);
	}

	//========================================
	// Play用カメラ
	//========================================
	if (m_pPlayCamera)
	{
		m_pPlayCamera->SetAspectRatio(aspect);
	}
}




//========================================
// 爆発範囲の描画
//========================================
void SceneGame::DrawExplosionRanges()
{
	for (auto& pObject : m_objects)
	{
		if (!pObject || !pObject->IsActive())
		{
			continue;
		}

		auto* pExplosion =
			pObject->GetComponent<ExplosionGimmickComponent>();

		if (pExplosion)
		{
			pExplosion->DrawExplosionRange();
		}
	}
}




//========================================
// グリッド描画処理
//========================================
void SceneGame::DrawDebugGrid()
{
#ifdef _DEBUG
	const int gridCount = 10;
	const float gridSize = 1.0f;
	const float extent = gridCount * gridSize;

	const XMFLOAT4 gridColor(0.5f, 0.5f, 0.5f, 1.0f);

	// ｘ方向とｚ方向にグリッドを生成
	for (int i = -gridCount; i <= gridCount; i++)
	{
		// 中央線はｘｙｚ軸と重なるので描画しない
		if (i == 0) continue;

		float offset = i * gridSize;

		// ｚ方向の線
		Geometory::AddLine
		(
			XMFLOAT3(offset, 0, -extent),
			XMFLOAT3(offset, 0, extent),
			gridColor
		);

		// ｘ方向の線
		Geometory::AddLine
		(
			XMFLOAT3(-extent, 0, offset),
			XMFLOAT3(extent, 0, offset),
			gridColor
		);
	}

	// ｘ軸：赤
	Geometory::AddLine
	(
		XMFLOAT3(-extent, 0, 0),
		XMFLOAT3(extent, 0, 0),
		XMFLOAT4(1, 0, 0, 1)
	);

	// ｙ軸：緑
	Geometory::AddLine
	(
		XMFLOAT3(0, 0, 0),
		XMFLOAT3(0, 5, 0),
		XMFLOAT4(0, 1, 0, 1)
	);

	// ｚ軸：青
	Geometory::AddLine
	(
		XMFLOAT3(0, 0, -extent),
		XMFLOAT3(0, 0, extent),
		XMFLOAT4(0, 0, 1, 1)
	);

	Geometory::DrawLines();
#endif
}




//========================================
// Play Modeを開始する処理
//========================================
#ifdef _DEBUG
void SceneGame::EnterPlayMode()
{
	// すでにPlay Modeなら何もしない
	if (!m_isEditMode) return;

	//========================================
	// Play用のオブジェクトを作る
	//========================================
	vector<unique_ptr<GameObject>> playObjects;

	// vectorにどれぐらい要素を入れるかが分かっている場合、
	// reserve で、あらかじめ必要な容量を確保する
	playObjects.reserve(m_objects.size());

	for (const auto& pObject : m_objects)
	{
		if (!pObject)
		{
			MessageBoxA(
				nullptr,
				"Null GameObject was found.",
				"Play Mode Error",
				MB_OK | MB_ICONERROR
			);
			return;
		}

		// Cloneで別のオブジェクトを生成
		unique_ptr<GameObject> pClone = pObject->Clone();

		// 複製失敗時
		if (!pClone)
		{
			MessageBoxA(
				nullptr,
				"Failed to clone GameObject.",
				"Play Mode Error",
				MB_OK | MB_ICONERROR
			);
			return;
		}

		playObjects.push_back(move(pClone));
	}

	//========================================
	// 元の編集オブジェクトを保管
	//========================================
	m_editObjects.swap(m_objects);

	//========================================
	// Play用の複製へ切り替える
	//========================================
	m_objects.swap(playObjects);

	// Play Modeへ変更
	m_isEditMode = false;
	ResetGamePlay();
}




//========================================
// Play Modeを終了する処理
//========================================
void SceneGame::ExitPlayMode()
{
	// すでにExit Modeなら何もしない
	if (m_isEditMode) return;

	//========================================
	// 編集用オブジェクトを復元
	//========================================
	m_objects.swap(m_editObjects);

	//========================================
	// Play用のオブジェクトを破棄
	//========================================
	m_boardPointer.Reset();
	m_collision.Reset();

	if (m_efkManager != nullptr)
	{
		m_efkManager->StopAllEffects();
	}

	m_damagePopups.Clear();
	m_editObjects.clear();
	m_gameReady = false;

	// Edit Modeへ変更
	m_isEditMode = true;
}
#endif
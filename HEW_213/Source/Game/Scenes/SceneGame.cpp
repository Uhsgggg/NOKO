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

#include "Engine/Audio/AudioManager.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/Geometory.h"

#include "Engine/Camera/CameraDebug.h"
#include "Engine/Camera/CameraPlay.h"
#include "Engine/Scene/Fade.h"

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
#include <wrl/client.h>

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

	// フェードアウトとフェードインの時間（秒）
	constexpr float kFadeSeconds = 0.25f;

	// ボス撃破後、リザルトへ移行するまでの待機時間（秒）
	constexpr float kBossResultDelaySeconds = 6.0f;

	// true: エフェクトの終了も待つ
	// false: 指定秒数だけ待つ
	constexpr bool kWaitForBossDeadEffect = false;

	// 元のステージを残したまま、
	// プレイ用のオブジェクトを複製する
	bool CloneStageObjects(
		const vector<unique_ptr<GameObject>>& source,
		vector<unique_ptr<GameObject>>& destination)
	{
		vector<unique_ptr<GameObject>> copies;

		copies.reserve(source.size());

		for (const auto& pObject : source)
		{
			if (!pObject) return false;

			auto pClone = pObject->Clone();

			if (!pClone) return false;

			copies.push_back(move(pClone));
		}

		// すべての複製が成功してから入れ替える
		destination.swap(copies);

		return true;
	}

	// ゲームウィンドウ内の
	// 新しい左クリックだけを受け付ける
	bool IsSceneClick()
	{
		if (!IsKeyTrigger(VK_LBUTTON))
		{
			return false;
		}

		HWND hWnd = GetActiveWindow();

		if (!hWnd || GetForegroundWindow() != hWnd)
		{
			return false;
		}

		POINT mouse{};
		RECT client{};

		return GetCursorPos(&mouse) &&
			   ScreenToClient(hWnd, &mouse) &&
			   GetClientRect(hWnd, &client) &&
			   PtInRect(&client, mouse);
	}
}




//========================================
// コンストラクタ
//========================================
SceneGame::SceneGame()
	: m_showDebugGrid(true)
{
	//========================================
	// カメラ
	//========================================
	
	// 編集用カメラはDebugのみ
#ifdef _DEBUG
	m_pCamera = make_unique<CameraDebug>();
#endif

	// Play用カメラはDebug・Release共通
	m_pPlayCamera = make_unique<CameraPlay>();

	// ステージ・エフェクト・HUDは
	// 起動時に一度だけ読み込む
	InitEffekseer();
	
	const bool stageLoaded = LoadGameplayStage();

	if (!m_hudRenderer.Initialize())
	{
		MessageBox(NULL, "HUD texture creation failed.",
			"HUD Error", MB_OK | MB_ICONERROR);
	}

	if (!m_fade.Initialize())
	{
		MessageBox(NULL, "Fade texture creation failed.",
			"Fade Error", MB_OK | MB_ICONERROR);
	}

	//========================================
	// ステージ読み込み結果の確認
	//========================================

	if (!stageLoaded)
	{
		// 読み込み失敗時もDebugのEditorで
		// 修正できるようにする
		auto pGround = make_unique<Ground>();

		pGround->SetPos(0.0f, 0.0f, 0.0f);
		pGround->SetScale(3.0f, 0.4f, 3.0f);
		pGround->SaveInitialTransform();

		m_objects.push_back(move(pGround));

		auto pGoal = make_unique<Goal>();

		pGoal->SetPos(0.0f, 1.0f, 0.0f);
		pGoal->SetScale(0.5f, 0.5f, 0.5f);
		pGoal->SaveInitialTransform();

		m_objects.push_back(move(pGoal));
	}

	//========================================
	// 起動時のモード設定
	//========================================

#ifndef _DEBUG
	// Releaseではタイトル画面から開始する
	if (stageLoaded)
	{
		EnterPlayMode(true);
	}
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
	m_efkRenderer = EffekseerRendererDX11::
		Renderer::Create(GetDevice(), GetContext(), 2000);

	if (m_efkManager == nullptr ||
		m_efkRenderer == nullptr)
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

	m_hitEffect          = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/HitEfc.efkefc", 0.5f);
	m_chargeEffect       = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/PlayerCharge.efkefc", 0.6f);
	m_shotEffect         = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/PlayerShot.efkefc", 0.65f);
	m_ExplosionEffect    = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/ExplosionEffect.efkefc", 0.55f);
	m_EnemyDeadEffect    = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/EnemyDeadEffect.efkefc", 0.65f);
	m_BossDeadEffect     = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/BossDeadEffect.efkefc", 0.6f);
	m_ExplosionPopEffect = Effekseer::Effect::Create(m_efkManager, u"Assets/Effect/ExplosionPopEffect.efkefc", 0.6f);
}




//========================================
// 更新処理
//========================================
void SceneGame::Update()
{
	// サウンドの更新
	UpdateAudio();

	// 更新で進める時間
	const float deltaTime = 1.0f / FPS;

#ifdef _DEBUG

	//========================================
	// F1でモード切り替え
	//========================================
	if (IsKeyTrigger(VK_F1))
	{
		if (m_isEditMode)
		{
			// Edit -> Play
			EnterPlayMode(false);
		}
		else
		{
			// Play -> Edit
			ExitPlayMode();
		}

		return;
	}

	//========================================
	// F3でタイトル画面からゲームを開始する
	//========================================
	if (m_isEditMode && IsKeyTrigger(VK_F3))
	{
		EnterPlayMode(true);

		return;
	}

	//========================================
	// Edit Modeの更新
	//========================================
	if (m_isEditMode)
	{
		UpdateColliderDebug();
		UpdateAnimations(deltaTime);

		m_pCamera->Update();

		return;
	}

	//========================================
	// F2でデバッグモニター切り替え
	//========================================
	if (m_screen == Screen::Playing &&
		IsKeyTrigger(VK_F2))
	{
		m_showDebugMonitor = !m_showDebugMonitor;
	}

#endif

	//========================================
	// ゲームプレイ以外ではズームを解除する
	//========================================
	
	// タイトル・リザルト・勝敗確定後はズームを戻す
	if (m_screen != Screen::Playing || m_result != 0)
	{
		m_pPlayCamera->SetDragZoomActive(false);
	}

	// カメラの演出を更新する
	m_pPlayCamera->Update();

	// 被弾シェイクだけはヒットストップ中も更新する
	UpdateHitShakes(deltaTime);

	// ゲーム本体はヒットストップ中に更新しない
	if (m_hitStopRemaining > 0.0f)
	{
		m_hitStopRemaining -= deltaTime;

		if (m_hitStopRemaining <= 0.000001f)
		{
			m_hitStopRemaining = 0.0f;
		}

		return;
	}

	//========================================
	// ヒットストップ中はゲーム内の時間を進めない
	//========================================

	if (m_hitStopRemaining > 0.0f)
	{
		// 残り時間を1フレーム分減らす
		m_hitStopRemaining -= deltaTime;

		// 浮動小数点の丸め誤差による余分な1フレームを防ぐ
		if (m_hitStopRemaining <= 0.000001f)
		{
			m_hitStopRemaining = 0.0f;
		}

		// ゲームの通常更新を行わず関数から抜ける
		return;
	}


	// フェード中は発射や追加の
	// シーン遷移を受け付けない
	const bool wasFading = !m_fade.IsFinish();

	m_fade.Update();

	// ゲーム開始の予約がある場合
	if (m_startRequested)
	{
		if (m_fade.IsFinish())
		{
			m_startRequested = false;

			// タイトルでは初期化済み
			// 再挑戦時だけ初期配置を複製する
			if (m_screen == Screen::Title ||
				RestartGameplay())
			{
				m_screen = Screen::Playing;
			}

			m_boardPointer.Reset();

			m_fade.SetFade(kFadeSeconds, true);
		}

		return;
	}

	if (wasFading) return;

	// 更新前の画面状態を保存する
	const Screen previousScreen = m_screen;

	//========================================
	// 現在の画面ごとの処理
	//========================================
	switch (m_screen)
	{
	case Screen::Title:

	case Screen::Result:

		if (m_gameReady && IsSceneClick())
		{
			RequestStart();
		}

		break;

	case Screen::Playing:

		if (IsKeyTrigger('R'))
		{
			RestartGameplay();
			return;
		}

		// ダメージ表示の更新
		m_damagePopups.Update(deltaTime);

		//========================================
		// 通常のゲームプレイ中
		//========================================
		if (m_result == 0)
		{
			UpdateGameplay(deltaTime);

			// 勝敗が決定したフレームに一度だけ実行する
			if (m_result != 0)
			{
				m_boardPointer.Reset();

				if (m_result == 1 && m_hasBoss)
				{
					// ボス撃破時は演出時間を確保する
					m_bossResultWaitRemaining =
						kBossResultDelaySeconds;

					// 待機時間が0で終了待ちも不要なら即時遷移する
					if (m_bossResultWaitRemaining <= 0.0f &&
						!kWaitForBossDeadEffect)
					{
						m_screen = Screen::Result;
					}
				}
				else
				{
					// 敗北・ボスなしステージの勝利は
					// 従来どおり即時遷移
					m_screen = Screen::Result;
				}
			}
		}
		//========================================
		// ボス撃破後の演出待機中
		//========================================
		else
		{
			// 勝利確定後は物理演算を行わず、
			// 演出だけを待つ
			m_bossResultWaitRemaining = (max)(
				0.0f,
				m_bossResultWaitRemaining - deltaTime
				);

			// ボスの死亡エフェクトが再生中か確認する
			const bool bossEffectPlaying =
				kWaitForBossDeadEffect &&
				m_efkManager != nullptr &&
				m_bossDeadHandle != -1 &&
				m_efkManager->Exists(m_bossDeadHandle);

			// 待機時間とエフェクト再生が終了したら遷移する
			if (m_bossResultWaitRemaining <= 0.0f &&
				!bossEffectPlaying)
			{
				m_screen = Screen::Result;
			}
		}

#ifdef _DEBUG
		UpdateColliderDebug();
#endif

		break;
	}

	// 衝突したこのフレームにヒットストップが開始された場合、
	// アニメーションとエフェクトの更新を実行しない
	if (m_hitStopRemaining > 0.0f) return;

	//========================================
	// リザルト画面への遷移時にエフェクトを一時停止
	//========================================
	if (previousScreen != Screen::Result &&
		m_screen == Screen::Result)
	{
		if (m_efkManager != nullptr)
		{
			m_efkManager->SetPausedToAllEffects(true);
		}
	}

	// 勝利演出の待機中とリザルトでは盤面を止める
	if (m_screen != Screen::Result && m_result == 0)
	{
		UpdateAnimations(deltaTime);
	}

	// エフェクトの更新
	if (m_efkManager != nullptr)
	{
		m_efkManager->Update();
	}

	//出現待ちのギミックを着地に合わせて出現させる
	UpdatePendingGimmicks(deltaTime);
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

#ifdef _DEBUG

	Camera& renderCamera = m_isEditMode
		? *m_pCamera
		: static_cast<Camera&>(*m_pPlayCamera);

#else

	Camera& renderCamera = *m_pPlayCamera;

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
		const XMFLOAT3 cameraPosition = renderCamera.GetPos();
		const XMFLOAT3 cameraLook = renderCamera.GetLook();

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
	ShaderList::SetCameraPos(renderCamera.GetPos());

	//========================================
	// カメラ行列の設定
	//========================================
	const XMFLOAT4X4 view =
		renderCamera.GetViewMatrix();
	const XMFLOAT4X4 projection =
		renderCamera.GetProjectionMatrix();

	Geometory::SetView(view);
	Geometory::SetProjection(projection);

	// FBXオブジェクトにもカメラ行列を設定
	FbxObject::SetCameraMatrices(view, projection);

	//========================================
	// すべてのGameOjbectを描画
	//========================================
	for (auto& pObject : m_objects)
	{
		if (!pObject) continue;

		// 撃破済みでも被弾シェイク中はモデルだけ表示する
		const auto* pFbx =
			dynamic_cast<const FbxObject*>(pObject.get());

		if (pObject->IsActive() ||
			(pFbx && pFbx->IsHitShaking()))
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
	if (m_efkRenderer != nullptr &&
		m_efkManager != nullptr)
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

		const XMFLOAT3 camPos = renderCamera.GetPos();
		Effekseer::Manager::LayerParameter layer;
		layer.ViewerPosition = Effekseer::Vector3D(camPos.x, camPos.y, camPos.z);
		m_efkManager->SetLayerParameter(0, layer);

		m_efkRenderer->SetProjectionMatrix(toEfk(renderCamera.GetProjectionMatrix(false)));
		m_efkRenderer->SetCameraMatrix(toEfk(renderCamera.GetViewMatrix(false)));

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
	
	// 3D背景はすべての画面で共通
	// 画面ごとにHUDだけを切り替える

#ifdef _DEBUG

	if (m_isEditMode)
	{
		DrawExplosionRanges();

		if (m_showDebugGrid)
		{
			DrawDebugGrid();
		}

		DrawColliderDebug();
		DrawColliderDebugPanel();
		DrawLightingDebugPanel();
		DrawShaderBindingDebugPanel();

		DrawEditor();

		return;
	}

#endif

	switch (m_screen)
	{
	case Screen::Title:

		m_hudRenderer.DrawTitle();

		break;

	case Screen::Playing:

		DrawExplosionRanges();

#ifdef _DEBUG

		DrawColliderDebug();

		if (m_fade.IsFinish())
		{
			DrawColliderDebugPanel();
			DrawLightingDebugPanel();
			DrawShaderBindingDebugPanel();
			DrawDamageMonitor();
			DrawMotionMonitor();
		}

#endif

		DrawGameplayHUD();

		break;

	case Screen::Result:

		m_hudRenderer.DrawResult(m_result, m_turn.GetRemainingShots());

		break;
	}

	// HUDの上にフェードを描画する
	m_fade.Draw();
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
	// 現在の深度設定を保存する
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthState;
	UINT stencil = 0;

	GetContext()->OMGetDepthStencilState(
		depthState.GetAddressOf(), &stencil);

	// モデルに隠れず爆発範囲を表示する
	SetDepthTest(false);

	// 頂点は既にワールド座標なので単位行列を使用する
	XMFLOAT4X4 worldMatrix;
	XMStoreFloat4x4(&worldMatrix, XMMatrixIdentity());

	Geometory::SetWorld(worldMatrix);

	for (auto& pObject : m_objects)
	{
		if (!pObject || !pObject->IsActive())
		{
			continue;
		}

		auto* pExplosion =
			pObject->GetComponent<ExplosionGimmickComponent>();

		if (!pExplosion ||
			!pExplosion->IsEnabled() ||
			pExplosion->HasExploded())
		{
			continue;
		}

		// 爆発範囲の線を登録する
		pExplosion->DrawExplosionRange();

		// 登録した線を実際に描画する
		Geometory::DrawLines();
	}

	// 元の深度設定を復元する
	GetContext()->OMSetDepthStencilState(
		depthState.Get(), stencil);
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
void SceneGame::EnterPlayMode(bool showTitle)
{
	// すでにPlay Modeなら何もしない
	if (!m_isEditMode) return;

	//========================================
	// Play用のオブジェクトを作る
	//========================================

	vector<unique_ptr<GameObject>> playObjects;

	if (!CloneStageObjects(m_objects, playObjects))
	{
		MessageBox(NULL, "Failed to clone GameObject.",
			"Play Mode Error", MB_OK | MB_ICONERROR);

		return;
	}

	//========================================
	// 元の編集オブジェクトを保管
	//========================================

	m_editObjects.swap(m_objects);

	//========================================
	// プレイ用の複製へ切り替える
	//========================================

	m_objects.swap(playObjects);

	// Play Modeへ変更
	m_isEditMode = false;

	// タイトル画面を経由するか判定する
	m_screen = showTitle
		? Screen::Title
		: Screen::Playing;

	// ゲーム開始の予約を解除する
	m_startRequested = false;

	// フェードの状態を初期化する
	m_fade.SetFade(0.0f, true);

	ResetGamePlay();
}

//========================================
// 再挑戦：保存済みの初期配置から複製する
//========================================
bool SceneGame::RestartGameplay()
{
	vector<unique_ptr<GameObject>> playObjects;

	if (!CloneStageObjects(m_editObjects, playObjects))
	{
		MessageBox(NULL, "Failed to clone GameObject.",
			"Play Mode Error", MB_OK | MB_ICONERROR);

		return false;
	}

	// 古い盤面はResetGamePlayで
	// 通知等を消した後に破棄される
	m_objects.swap(playObjects);

	ResetGamePlay();

	return m_gameReady;
}




void SceneGame::RequestStart()
{
	if (m_startRequested ||
		!m_fade.IsFinish())
	{
		return;
	}

	// 決定音を再生する
	AudioManager::PlaySE(SoundID::Decide);

	m_startRequested = true;

	m_boardPointer.Reset();

	m_fade.SetFade(kFadeSeconds, false);
}

void SceneGame::UpdateHitShakes(float deltaTime)
{
	//========================================
	// すべてのFBXモデルの被弾シェイクを更新
	//========================================

	for (auto& object : m_objects)
	{
		if (!object)
		{
			continue;
		}

		FbxObject* pFbx =
			dynamic_cast<FbxObject*>(object.get());

		if (pFbx)
		{
			// ヒットストップ中でも描画用の振動を進める
			pFbx->UpdateHitShake(deltaTime);
		}
	}

	//========================================
	// 振動が終了した撃破済みモデルを処理
	//========================================

	for (auto it = m_pendingHitDeaths.begin();
		it != m_pendingHitDeaths.end();)
	{
		FbxObject* pFbx = it->pObject;

		// 振動中は死亡演出をまだ再生しない
		if (pFbx && pFbx->IsHitShaking())
		{
			++it;
			continue;
		}

		// 有効なオブジェクトの場合のみ死亡演出を再生
		if (pFbx)
		{
			if (it->isBoss)
			{
				AudioManager::PlaySE(SoundID::BossDead, 1.0f);
				PlayBossDeadEffect(*pFbx);
			}
			else
			{
				AudioManager::PlaySE(SoundID::EnemyDead);
				PlayEnemyDeadEffect(*pFbx);
			}
		}

		// 処理済みの情報を削除する
		it = m_pendingHitDeaths.erase(it);
	}
}

void SceneGame::UpdateAnimations(float deltaTime)
{
	// 物理ステップとは分離し、
	// 1フレームに1回だけ更新する
	for (auto& object : m_objects)
	{
		if (!object || !object->IsActive())
		{
			continue;
		}

		if (auto* fbx = dynamic_cast<FbxObject*>(object.get()))
		{
			fbx->UpdateAnimation(deltaTime);
		}
	}
}




//========================================
// サウンドの更新
//========================================
void SceneGame::UpdateAudio()
{
	// Edit Modeではサウンドを再生しない
	if (m_isEditMode)
	{
		AudioManager::StopAll();

		return;
	}

	// 現在の画面に対応したBGMを再生する
	switch (m_screen)
	{
	case Screen::Title:

		AudioManager::PlayBGM(SoundID::TitleBGM, 0.7f);

		break;

	case Screen::Playing:

		AudioManager::PlayBGM(
			SoundID::GameplayBGM
		);

		break;

	case Screen::Result:

		AudioManager::PlayBGM(
			SoundID::ResultBGM
		);

		break;
	}
}




//========================================
// Play Modeを終了する処理
//========================================
#ifdef _DEBUG
void SceneGame::ExitPlayMode()
{
	// すでにExit Modeなら何もしない
	if (m_isEditMode) return;

	//========================================
	// Play用のオブジェクトを破棄
	//========================================

	m_boardPointer.Reset();
	m_collision.Reset();

	m_hitStopRemaining = 0.0f;

	if (m_efkManager != nullptr)
	{
		m_efkManager->StopAllEffects();
	}

	m_chargeHandle = -1;
	m_pendingGimmicks.clear();

	m_damagePopups.Clear();
	m_damageDebugStats.clear();

	//========================================
	// 編集用オブジェクトを復元
	//========================================
	m_objects.swap(m_editObjects);

	m_editObjects.clear();

	m_gameReady = false;
	// Edit Modeへ変更
	m_isEditMode = true;

	m_screen = Screen::Title;
	m_startRequested = false;

	m_fade.SetFade(0.0f, true);
}
#endif
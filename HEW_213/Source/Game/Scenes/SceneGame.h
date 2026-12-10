#ifndef __SCENE_GAME_H__
#define __SCENE_GAME_H__

#include "Engine/Camera/Camera.h"
#include "Engine/Scene/GameObject.h"
#include "Engine/Graphics/StaticFbxModel.h"
#include "Engine/Scene/Scene.h"

#include "Game/Components/SpawnPointComponent.h"

#include "Game/Input/BoardPointer.h"

#include "Game/Systems/CollisionSystem.h"
#include "Game/Systems/TurnSystem.h"

#include "Game/UI/HudRenderer.h"
#include "Game/UI/DamagePopupManager.h"

#include <vector>
#include <memory>
#include <Effekseer.h>
#include <EffekseerRendererDX11.h>

#ifdef _DEBUG
#include <unordered_map>
#include <string>
#endif

class CameraPlay;

class SceneGame : public Scene
{	
public:
	SceneGame();
	~SceneGame();

	void Update() final;
	void Draw() final;

	void OnResize(unsigned int width, unsigned int height) override;

private:
	void DrawDebugGrid();
	void ResetGamePlay();
	void UpdateGameplay(float deltaTime);
	void UpdatePlayerInput();
	void UpdatePhysics(float deltaTime);
	void ApplyCollisionNotices(const std::vector<CollisionNotice>& notices);
	void ApplyGimmickNotices(const std::vector<GimmickHitNotice>& notices);
	bool AnyMoving() const;
	void FinishTurn();
	bool FindSpawnPosition(GameObject& object, SpawnPointType type);
	bool SpawnEnemy();
	bool SpawnGimmick();
	void UpdateHUD();
	void DrawGameplayHUD();
	bool LoadGameplayStage();
	void InitEffekseer();
	void UpdateChargeEffekt();
	void PlayEnemyDeadEffect(const GameObject& enemy);
	void PlayBossDeadEffect(const GameObject& boss);
	void DrawExplosionRanges();

private: // main
	// GameObjectをまとめて管理する
	std::vector<std::unique_ptr<GameObject>> m_objects;
	
	// Hierarchyで選択中のオブジェクト番号
	//int m_selectedObjectIndex;

	// 編集専用カメラ
	std::unique_ptr<Camera> m_pCamera;

	// プレイ専用カメラ
	std::unique_ptr<CameraPlay> m_pPlayCamera;

	// グリッドを表示するかどうか
	bool m_showDebugGrid;

private: // Systems
	CollisionSystem m_collision;
	TurnSystem m_turn;
	HudRenderer m_hudRenderer;
	DamagePopupManager m_damagePopups;
#ifndef _DEBUG
	// 仮タイトル表示。独立したタイトルシーンを作成した場合は無効にする
	bool m_showTemporaryTitle = HudLayout::EnableTemporaryTitle;
#endif
	HudView m_hud;
	int m_result = 0; // 0: playing, 1: clear, 2: game over
	int m_completedShots = 0;
	int m_spawnSerial = 0;
	int m_gimmickSpawnSerial = 0;
	int m_hasBoss = false;
	int m_hadEnemies = false;
	BoardPointer m_boardPointer;
	bool m_gameReady = false;
	float m_arrowY = 0.65f;
	
	Effekseer::ManagerRef m_efkManager;
	EffekseerRenderer::RendererRef m_efkRenderer;
	Effekseer::EffectRef m_hitEffect;
	Effekseer::EffectRef m_chargeEffect;
	Effekseer::EffectRef m_shotEffect;
	Effekseer::EffectRef m_ExplosionEffect;
	Effekseer::EffectRef m_EnemyDeadEffect;
	Effekseer::EffectRef m_BossDeadEffect;
	Effekseer::Handle m_chargeHandle = -1;

	// ワールド共通の点光源を使うかどうか
	bool m_useWorldPointLight = true;

	// ワールド共通のライト色
	DirectX::XMFLOAT4 m_worldLightColor = { 1.0f, 1.0f, 1.0f, 1.0f };

	// 平行光源の方向
	DirectX::XMFLOAT3 m_worldLightDirection = { 0.5f, -1.0f, 0.0f };

	// カメラ追従をOFFにしたときのライトのワールド座標
	DirectX::XMFLOAT3 m_lightPosition = { -25.0f, 50.0f, 0.0f };

	// カメラの前方向へ光源を移動する距離（カメラ回転時の変化も確認できる）
	float m_cameraLightForwardOffset = 1.5f;

#ifdef _DEBUG
private: // Debug
	bool m_bShowColliders = true;
	void UpdateColliderDebug();
	void DrawColliderDebug();
	void DrawColliderDebugPanel();
	void DrawLightingDebugPanel();
	void DrawShaderBindingDebugPanel();
	void DrawDamageMonitor();
	void DrawMotionMonitor();
	// Play Modeを開始する
	void EnterPlayMode();
	void DrawEditor();

	// Play Modeを終了する
	void ExitPlayMode();

	// true  : Edit Mode
	// false : Play Mode
	bool m_isEditMode = true;

	// Play中に編集用のGameObjectを保管する
	std::vector<std::unique_ptr<GameObject>> m_editObjects;

	// 攻撃履歴
	struct DamageDebugStats
	{
		// 最後に計算されたダメージ
		int lastCalculateDamage = 0;
		// 最後に実際に与えたダメージ
		int lastAppliedDamage = 0;
		// 累計で与えたダメージ
		int lastReflectionCount = 0;
		// 攻撃した回数
		int hitCount = 0;
		// 最後に攻撃した相手
		long long totalAppliedDamage = 0;
		// 最後の攻撃時の反射回数
		std::string lastTargetName;
	};

	// キャラクターごとに記録する
	std::unordered_map<const GameObject*, DamageDebugStats> m_damageDebugStats;
	//std::unordered_map<const GameObject*, BallMotionComponent> m_motionDebugStats;

	// 戦闘デバッグモニターを表示するかしないか
	bool m_showDebugMonitor = true;
	// エディターカメラの位置にライトを合わせるか
	bool m_lightFollowsEditorCamera = false;

#endif
};

#endif // __SCENE_GAME_H__
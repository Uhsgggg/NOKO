#include "SceneGame.h"

#include "Engine/Audio/AudioManager.h"

#include "Engine/Camera/CameraPlay.h"
#include "Engine/Debug/DebugEditor.h"
#include "Engine/Graphics/Geometory.h"

#include "Game/Serialization/SceneSerializer.h"
#include "Game/Components/BallMotionComponent.h"
#include "Game/Components/ColliderComponent.h"
#include "Game/Components/HealthComponent.h"
#include "Game/Components/MoveComponent.h"
#include "Game/Components/PlayerInputComponent.h"
#include "Game/Components/PlayerLaunchComponent.h"
#include "Game/Components/ReflectionCounterComponent.h"
#include "Game/Components/SpawnPointComponent.h"

#include "Game/Objects/GameObjectFactory.h"
#include "Game/Objects/PrimitiveObject.h"
#include "Game/Objects/FbxObject.h"

#include "Game/Systems/DamageFormula.h"

#include "Game/UI/HudPresenter.h"
#include "Game/UI/ScreenProjection.h"


#ifdef _DEBUG
#include "imgui.h"
using namespace ImGui;
#endif

#include <Windows.h>
#include <cmath>
#include <string>
#include <climits>

using namespace DirectX;
using namespace std;

namespace
{
	// ステージの保存先
	const char* const kStageFilePath =
		"Assets/Stages/Stage01.json";

	//========================================
	// 各パラメータの設定
	//========================================
	
	// 雑魚敵が出現するまでの待機時間
	constexpr float kEnemyAppearDelaySeconds = 0.7f;
	// 手数
	constexpr int kShots = 10;
	// 敵が追加されるまでのターン
	constexpr int kWaveInterval = 3;
	// 1ウェーブごとに追加される雑魚敵の数
	constexpr int kEnemySpawnCount = 3;
	// 1ウェーブごとに追加されるギミックの数
	constexpr int kGimmickSpawnCount = 2;
	// 基礎ダメージ
	constexpr float kBaseDamage = 10.0f;
	// 反射倍率
	constexpr float kReflectionMultiplier = 1.1f;
	// 敵がボスに衝突した場合の倍率
	constexpr int kEnemyBossDamageMultiplier = 3;
	// 発射時に揺らす最大振幅
	constexpr float kShotShakeAmplitude = 0.3f;
	// 発射時のシェイク持続時間
	constexpr float kShotShakeDurationSeconds = 0.14f;
	// ヒットストップが発生するダメージ数
	constexpr int kHeavyHitDamageThreshould = 5000;
	// 被弾した敵・ボス自身が振動する最大移動量
	constexpr float kHeavyHitModelShakeAmplitude = 0.5f;
	// ヒットストップが終わった後も短時間震える
	constexpr float kHeavyHitModelShakeDurationSeconds = 0.20f;
	// ヒットストップ持続時間
	constexpr float kHeavyHitStopDurationSeconds = 0.10f;

	template <class T> T* Enabled(GameObject& object)
	{
		T* pObject = object.GetComponent<T>();
		if (!pObject || !pObject->IsEnabled()) return nullptr;
		return pObject;
	}

	// 引数で指定したGameObjectが、指定した役割を持っているか調べる
	bool Role(GameObject& o, GameRole role)
	{
		auto* p = Enabled<ColliderComponent>(o);
		return p && p->GetConfig().role == role;
	}

	GameObject* Player(const vector<unique_ptr<GameObject>>& objects)
	{
		for (const auto& p : objects)
		{
			if (p && p->IsActive() && Role(*p, GameRole::Player))
			{
				return p.get();
			}
		}

		return nullptr;
	}
	BoardVec2 Position(const GameObject& o)
	{
		const auto& transform = o.GetTransform();
		return { transform.position[0], transform.position[2] };
	}
}

//========================================
// エディタの処理とは分けて管理する
//========================================
bool SceneGame::LoadGameplayStage()
{
	string error;
	if (SceneSerializer::Load(
		kStageFilePath, m_objects, *m_pPlayCamera, error))
	{
		m_collision.Reset();
		return true;
	}
	m_gameReady = false;
	MessageBoxA(nullptr, error.c_str(), "Stage Load Error", MB_OK | MB_ICONERROR);
	return false;
}

// ゲーム初期化
void SceneGame::ResetGamePlay()
{
	m_hitStopRemaining = 0.0f;

	m_damagePopups.Clear();

	m_collision.Reset();

	if (m_efkManager != nullptr)
	{
		m_efkManager->StopAllEffects();
	}

	m_turn.Reset(kShots);
	m_boardPointer.Reset();

	m_result = 0;

	// ボス撃破演出の待機状態をリセットする
	m_bossResultWaitRemaining = 0.0f;
	m_bossDeadHandle = -1;

	m_completedShots = 0;
	m_spawnSerial = 0;
	m_gimmickSpawnSerial = 0;
	m_pendingGimmicks.clear();
	m_hasBoss = false;
	m_hadEnemies = false;

#ifdef _DEBUG
	m_damageDebugStats.clear();
#endif

	// 全てのオブジェクトからプレイヤーの情報を取得して無効化する
	for (auto& pPlayer : m_objects)
	{
		if (!pPlayer) continue;

		// 生成地点はゲーム中に描画・衝突・更新させない
		if (pPlayer->HasComponent<SpawnPointComponent>())
		{
			pPlayer->SetActive(false);
			continue;
		}

		pPlayer->SetActive(true);

		auto* pMotion = Enabled<BallMotionComponent>(*pPlayer);
		auto* pOld = pPlayer->GetComponent<MoveComponent>();
		auto* pCounter = Enabled<ReflectionCounterComponent>(*pPlayer);
		auto* pHP = Enabled<HealthComponent>(*pPlayer);
		auto* pInput = Enabled<PlayerInputComponent>(*pPlayer);

		if (pMotion)
		{
			pMotion->Stop();

			if (pOld) pOld->SetEnabled(false);
		}

		if (pCounter) pCounter->Reset();
		if (pHP) pHP->Reset(pHP->GetMaxHP());
		if (pInput) pInput->Cancel();

		if (Role(*pPlayer, GameRole::Boss)) m_hasBoss = true;
		if (Role(*pPlayer, GameRole::Enemy)) m_hadEnemies = true;
	}

	// プレイヤーを取得
	GameObject* pPlayer = Player(m_objects);

	m_gameReady = false;

	// コンポーネントを取得
	if (pPlayer)
	{
		m_gameReady =
			Enabled<PlayerInputComponent>(*pPlayer) &&
			Enabled<PlayerLaunchComponent>(*pPlayer) &&
			Enabled<BallMotionComponent>(*pPlayer);
	}

	if (!m_gameReady)
	{
		MessageBox(
			NULL,"Player components missing. Check Stage01.json",
			"Game Setup", MB_OK | MB_ICONERROR);
	}

	UpdateHUD();
}

//　マウスから発射まで
void SceneGame::UpdatePlayerInput()
{
	//========================================
	// プレイヤーの取得
	//========================================

	GameObject* pPlayer = Player(m_objects);
	
	if (!pPlayer)
	{
		// プレイヤーが存在しない場合はズームを解除する
		if (m_pPlayCamera)
		{
			m_pPlayCamera->SetDragZoomActive(false);
		}

		m_boardPointer.Reset();
		return;
	}

	//========================================
	// 必要なコンポーネントの取得
	//========================================

	auto* pInput = Enabled<PlayerInputComponent>(*pPlayer);
	auto* pLaunch = Enabled<PlayerLaunchComponent>(*pPlayer);
	auto* pMotion = Enabled<BallMotionComponent>(*pPlayer);

	// 発射できない状態なら入力とズームを解除する
	if (!pInput || !pLaunch || !pMotion ||
		!m_pPlayCamera || !m_turn.CanLaunch())
	{
		m_boardPointer.Reset();

		if (pInput)
		{
			pInput->Cancel();
		}

		if (m_pPlayCamera)
		{
			m_pPlayCamera->SetDragZoomActive(false);
		}

		return;
	}

	//========================================
	// マウスのドラッグ状態を更新する
	//========================================

	PointerFrame frame = m_boardPointer.BuildFrame(*m_pPlayCamera);

	pInput->Sample(frame, true);

	// スペースキーによるドラッグキャンセル
	if (!DebugEditor::WantsKeyboard() &&
		pInput->TryCanelDrag(m_boardPointer))
	{
		// キャンセルした場合はズームを解除する
		m_pPlayCamera->SetDragZoomActive(false);
		return;
	}

	//========================================
	// ドラッグ中のズームを更新する
	//========================================

	// ノコを引っ張っているか確認する
	const bool dragging = pInput->GetAim().dragging;

	// 現在のドラッグ状態をカメラへ通知する
	m_pPlayCamera->SetDragZoomActive(dragging);

	//========================================
	// 発射速度を求める
	//========================================

	BoardVec2 velocity;

	if (!pLaunch->TryBuildVelocity(pInput->GetAim(), velocity))
	{
		return;
	}

	float speed = 
		sqrt(velocity.x * velocity.x + velocity.z * velocity.z);

	// 発射速度が小さすぎる場合は発射しない
	if (speed <= pMotion->GetStopSpeed())
	{
		return;
	}

	// 手数を消費できなければ発射しない
	if (!m_turn.TryConsumeShot())
	{
		return;
	}

	//========================================
	// 発射前の反射状態を初期化する
	//========================================

	m_collision.Reset();

	for (auto& pObject : m_objects)
	{
		if (!pObject || !pObject->IsActive())
		{
			continue;
		}

		auto* pCounter =
			Enabled<ReflectionCounterComponent>(*pObject);

		if (pCounter)
		{
			pCounter->Reset();
		}
	}

	//========================================
	// プレイヤーを発射する
	//========================================

	// 計算した速度をプレイヤーへ設定する
	pMotion->SetVelocity(velocity);

	// 発射音を鳴らす
	AudioManager::PlaySE(SoundID::Launch);

	//========================================
	// 発射時のカメラシェイク
	//========================================

	// 実際に発射されたときだけシェイクを開始する
	m_pPlayCamera->StartShake(
		kShotShakeAmplitude,
		kShotShakeDurationSeconds
	);

	//========================================
	// 発射後の入力・ズームの解除
	//========================================

	// ドラッグ情報を初期化する
	pInput->Cancel();

	// 発射したらズームを元に戻し始める
	m_pPlayCamera->SetDragZoomActive(false);

	//========================================
	// 発射エフェクト
	//========================================

	if (m_efkManager != nullptr &&
		m_shotEffect != nullptr)
	{
		const auto& pos =
			pPlayer->GetTransform().position;

		m_efkManager->Play(
			m_shotEffect,
			pos[0],
			pos[1],
			pos[2]
		);
	}
}

//========================================
// 毎フレーム処理
//========================================
void SceneGame::UpdateGameplay(float deltaTime)
{
	if (!m_gameReady || m_result)
	{
		m_boardPointer.Reset();
		return;
	}

	// 発射入力とチャージエフェクト
	UpdatePlayerInput();
	UpdateChargeEffekt();

	if (m_turn.IsResolving())
	{
		UpdatePhysics(deltaTime);

		// ヒットストップ中はターン終了も判定しない
		if (m_hitStopRemaining <= 0.0f &&
			m_result == 0 &&
			m_turn.EndIfStopped(AnyMoving()))
		{
			FinishTurn();
		}
	}

	UpdateHUD();
}

// 物理更新
void SceneGame::UpdatePhysics(float deltaTime)
{
	// 移動と衝突を毎フレーム4回に分ける
	for (int i = 0; i < 4; ++i)
	{
		for (auto& pObject : m_objects)
		{
			if (pObject && pObject->IsActive())
			{
				pObject->Update(deltaTime / 4);
			}
		}

		// 通常のダメージ通知
		vector<CollisionNotice> notices;
		vector<GimmickHitNotice> gimmickNotices;

		m_collision.Step(m_objects, notices, gimmickNotices);

		// 衝突が発生した回数だけSEを再生する
		for (size_t hitIndex = 0;
			hitIndex < m_collision.GetHitEvents().size();
			++hitIndex)
		{
			AudioManager::PlaySE(SoundID::Hit, 0.1f);
		}

		//壁・敵に当たった場所でヒットエフェクトを再生
		if (m_efkManager != nullptr && m_hitEffect != nullptr)
		{
			for (const HitEvent& hit : m_collision.GetHitEvents())
			{
				m_efkManager->Play(m_hitEffect, hit.x, hit.y, hit.z);
			}
		}

		ApplyCollisionNotices(notices);
		ApplyGimmickNotices(gimmickNotices);

		//========================================
		// ヒットストップの開始判定
		//========================================

		// 大ダメージが発生した瞬間に残りの物理更新を止める
		// 速度は変更しないため、終了後も反射が継続する
		if (m_hitStopRemaining > 0.0f) return;

		//========================================
		// ボス撃破時の即時クリア判定
		//========================================
		if (m_hasBoss)
		{
			bool bossAlive = false;

			for (const auto& pObject : m_objects)
			{
				if (!pObject || !pObject->IsActive())
				{
					continue;
				}

				if (Role(*pObject, GameRole::Boss))
				{
					bossAlive = true;
					break;
				}
			}

			// ボスが全滅した瞬間にクリアする
			if (!bossAlive)
			{
				m_result = 1;
				return;
			}
		}
	}
}

void SceneGame::StartHitStop(float durationSeconds)
{
	if (durationSeconds <= 0.0f) return;

	// すでに停止中なら、長い方の残り時間を採用する
	m_hitStopRemaining = (max)(m_hitStopRemaining, durationSeconds);
}

// HPへ通知を渡す
void SceneGame::ApplyCollisionNotices(const vector<CollisionNotice>& notices)
{
	// CollisionSystemが攻撃できる組み合わせだけを通知する
	for (const CollisionNotice& notice : notices)
	{
		GameObject* pTarget = notice.target;

		if (!notice.attacker || !pTarget) continue;
		if (!notice.attacker->IsActive() || !pTarget->IsActive()) continue;

		auto* pHP = Enabled<HealthComponent>(*pTarget);

		if (!pHP) continue;

		int calculatedDamage =
			DamageFormula::Calculate(
				kBaseDamage,
				kReflectionMultiplier,
				notice.attackLevel
			);

		// 雑魚敵がボスに衝突した場合
		if (Role(*notice.attacker, GameRole::Enemy) &&
			Role(*pTarget, GameRole::Boss))
		{
			// int型の上限を超えないようにする
			if (calculatedDamage > INT_MAX / kEnemyBossDamageMultiplier)
			{
				calculatedDamage = INT_MAX;
			}
			else
			{
				calculatedDamage *= kEnemyBossDamageMultiplier;
			}
		}

		// 実際に減少したHPを記録
		const int actualDamage = pHP->ApplyDamage(calculatedDamage);

		//========================================
		// 一定ラインのダメージに到達した時の演出
		//========================================

		// 1回の実ダメージが一定以上なら、被弾したモデルだけを揺らす
		// 同一サブステップで複数体が被弾した場合も、それぞれ振動する
		if (actualDamage >= kHeavyHitDamageThreshould)
		{
			if (auto* pFbx = dynamic_cast<FbxObject*>(pTarget))
			{
				pFbx->StartHitShake(
					kHeavyHitModelShakeAmplitude,
					kHeavyHitModelShakeDurationSeconds
				);
			}

			// ヒットストップと強いSEは同時に多重発動させない
			if (m_hitStopRemaining <= 0.0f)
			{
				AudioManager::PlaySE(SoundID::Hit, 1.0f);

				StartHitStop(kHeavyHitStopDurationSeconds);
			}
		}

		//========================================
		// 雑魚敵のダメージ表示を生成する
		//========================================
		if (actualDamage > 0 &&
			Role(*pTarget, GameRole::Enemy) ||
			Role(*pTarget, GameRole::Boss))
		{
			// ダメージを受けた敵の座標を取得する
			const auto& targetWorldPosition =
				pTarget->GetTransform().position;

			// ダメージ表示に使用するワールド座標を生成する
			const XMFLOAT3 damageWorldPosition(
				targetWorldPosition[0],
				targetWorldPosition[1],
				targetWorldPosition[2]
			);

			// 敵の座標と実際に受けたダメージを登録する
			m_damagePopups.Spawn(
				damageWorldPosition,
				actualDamage
			);
		}

#ifdef _DEBUG
		// 攻撃したGameObjectの履歴を取得
		DamageDebugStats& stats = m_damageDebugStats[notice.attacker];

		// 今回の攻撃情報を保存
		stats.lastCalculateDamage = calculatedDamage;
		stats.lastAppliedDamage = actualDamage;
		stats.lastReflectionCount = notice.reflectionCount;

		// 最後に攻撃した相手の名前
		stats.lastTargetName = pTarget->GetName();

		// 累計ダメージと攻撃回数
		stats.totalAppliedDamage += actualDamage;

		++stats.hitCount;
#endif

		if (pHP->IsDead())
		{
			// ゲーム上は即座に倒す
			auto* pMotion = Enabled<BallMotionComponent>(*pTarget);
			if (pMotion) pMotion->Stop();

			const bool isBoss = Role(*pTarget, GameRole::Boss);
			const bool isEnemy = Role(*pTarget, GameRole::Enemy);
			auto* pFbx = dynamic_cast<FbxObject*>(pTarget);

			// 大ダメージで撃破した場合は震え終わるまで死亡演出を待つ
			if (pFbx && pFbx->IsHitShaking() && (isEnemy || isBoss))
			{
				m_pendingHitDeaths.push_back({ pFbx, isBoss });
			}
			else
			{
				// 通常の撃破は従来どおり
				if (isEnemy)
				{
					AudioManager::PlaySE(SoundID::EnemyDead);
					PlayEnemyDeadEffect(*pTarget);
				}

				if (isBoss)
				{
					AudioManager::PlaySE(SoundID::BossDead, 1.0f);
					PlayBossDeadEffect(*pTarget);
				}
			}

			pTarget->SetActive(false);
		}
	}
}

// 全停止の確認
bool SceneGame::AnyMoving() const
{
	// 動いているプレイヤーと敵だけを順に調べる
	for (const auto& p : m_objects)
	{
		if (!p || !p->IsActive()) continue;
		if (!Role(*p, GameRole::Player) &&
			!Role(*p, GameRole::Enemy)) continue;
		// 1体でも動いていれば true
		auto* pMotion = Enabled<BallMotionComponent>(*p);
		if (pMotion && pMotion->IsMoving()) return true;
	}
	// 最後まで見つからなければ false
	return false;
}

// 勝敗と敵追加
void SceneGame::FinishTurn()
{
	
	
	++m_completedShots;
	bool bossAlive = false;
	bool enemyAlive = false;

	for (const auto& p : m_objects)
	{// ボス、敵が生きているか調べる
		if (!p || !p->IsActive()) continue;
		if (Role(*p, GameRole::Boss)) bossAlive = true;
		if (Role(*p, GameRole::Enemy)) enemyAlive = true;
	}

	// クリアしているか判定
	if (m_hasBoss && !bossAlive)
	{
	     m_result = 1;
	}
	else if (!m_hasBoss && m_hadEnemies && !enemyAlive)
	{
		m_result = 1;
	}
	// 手数が 0 ならゲームオーバー
	else if (m_turn.GetRemainingShots() == 0)
	{
		m_result = 2;
		
	}
	// ウェーブごとに敵とギミックを追加
	else if (m_completedShots % kWaveInterval == 0)
	{
		// 雑魚敵の生成
		for (int i = 0; i < kEnemySpawnCount; ++i)
		{
			if (!SpawnEnemy()) break;
		}
		// ギミック生成
		for (int i = 0; i < kGimmickSpawnCount; ++i)
		{
			if (!SpawnGimmick()) break;
		}
	}
}

// 敵を空いている場所に作る
bool SceneGame::SpawnEnemy()
{
	// ステージの空き位置を決まった順で確認
	// 重なっている場所には出さないようにする
	auto pSpawn = GameObjectFactory::CreateEnemy();

	if (!pSpawn) return false;

	// 空いている敵用の生成地点を探索する
	if (!FindSpawnPosition(
		*pSpawn, SpawnPointType::Enemy))
	{
		return false;
	}

	// オブジェクト名の重複を防止する
	string name;
	bool exists;

	do
	{
		name = "WaveEnemy_" +
			to_string(++m_spawnSerial);

		exists = false;

		for (auto& pObject : m_objects)
		{
			if (pObject && pObject->GetName() == name)
			{
				exists = true;
				break;
			}
		}

	} while (exists);

	pSpawn->SetName(name);

	// 生成地点を初期座標として保存する
	pSpawn->SaveInitialTransform();

	//出現エフェクトを再生して、着地するまで出現を待つ
	if (m_efkManager != nullptr && m_ExplosionPopEffect != nullptr)
	{
		const auto& position = pSpawn->GetTransform().position;
		const Effekseer::Handle handle = m_efkManager->Play(m_ExplosionPopEffect, position[0], position[1], position[2]);

		//再生できた時だけ、エフェクトに合わせて出現を遅らせる
		if (handle != -1)
		{
			pSpawn->SetActive(false);

			m_pendingGimmicks.push_back({ pSpawn.get(), handle, kEnemyAppearDelaySeconds });
		}
	}

	// Sceneに登録する
	m_objects.push_back(move(pSpawn));

	return true;
}

// HUDに渡す数値を集める
void SceneGame::UpdateHUD()
{
	HudInput data;

	// 残りの発射回数
	data.remainingShots = m_turn.GetRemainingShots();
	// あと何手で敵が追加されるか
	int shotsUntilNextWave = kWaveInterval - (m_completedShots % kWaveInterval);
	data.shotsUntilNextWave = shotsUntilNextWave;
	// 残りの手数
	int shots = m_turn.GetRemainingShots();
	if (m_turn.IsResolving()) ++shots;

	vector<GameObject*> enemies;
	float maxDrag = 3;
	for (auto& p : m_objects)
	{
		if (p)
		{
			if (Role(*p, GameRole::Boss))
			{
				if (auto* h = Enabled<HealthComponent>(*p))
				{
					data.bossHP = h->GetHP();
					data.bossMaxHP = h->GetMaxHP();
				}
			}
			if (p->IsActive() && Role(*p, GameRole::Enemy))
			{
				if (auto* h = Enabled<HealthComponent>(*p))
				{
					enemies.push_back(p.get());
					// 最大HPが0の場合は除算しない。
					float healthRatio = 0.0f;
					if (h->GetMaxHP() > 0)
					{
						healthRatio = float(h->GetHP()) / h->GetMaxHP();
					}
					data.enemyHPRatios.push_back(float(h->GetHP()) / h->GetMaxHP());
				}
			}
			if (p->IsActive() && Role(*p, GameRole::Player))
			{
				data.playerPosition = Position(*p);
				m_arrowY = p->GetTransform().position[1] + 0.6f;
				if (auto* input = Enabled<PlayerInputComponent>(*p))
				{
					data.aim = input->GetAim();
				}
				if (auto* l = Enabled<PlayerLaunchComponent>(*p))
				{
					maxDrag = l->GetMaxDrag();
				}
			}
		}
	}

	m_hud = HudPresenter::Build(data, maxDrag);
	for (size_t i = 0; i < enemies.size(); ++i)
	{
		HudColor color = m_hud.enemyColors[i];
		enemies[i]->SetColor(XMFLOAT4(color.r, color.g, color.b, color.a));
	}
}

// 矢印とHUDを描く
void SceneGame::DrawGameplayHUD()
{
	if (!m_gameReady) return;

	HudAimScreen aimScreen{};
	aimScreen.showMarker = m_hud.showDragMarker;
	aimScreen.marker = m_hud.dragStartClient;
	if (m_hud.showArrow && m_pPlayCamera)
	{
		const BoardVec2 & arrowStart = m_hud.arrowStart;
		const BoardVec2 & arrowEnd = m_hud.arrowEnd;
		const XMFLOAT3 arrowStartWorld(arrowStart.x, m_arrowY, arrowStart.z);
		const XMFLOAT3 arrowEndWorld(arrowEnd.x, m_arrowY, arrowEnd.z);
		const bool startProjected = ProjectToClient(*m_pPlayCamera, arrowStartWorld, aimScreen.start);
		const bool endProjected = ProjectToClient(*m_pPlayCamera, arrowEndWorld, aimScreen.end);
		aimScreen.showArrow = startProjected && endProjected;
	}

	//========================================
	// 雑魚敵のダメージ表示
	//========================================
	if (m_pPlayCamera)
	{
		// ダメージ表示に必要な画面座標と透明度を取得する
		const vector<HudDamageNumber> damageNumbers =
			m_damagePopups.BuildView(*m_pPlayCamera);

		// ダメージの数字を描画する
		m_hudRenderer.DrawDamageNumbers(damageNumbers);
	}

	m_hudRenderer.Draw(m_hud, m_hasBoss, 0, aimScreen);
}

#ifdef _DEBUG
void SceneGame::DrawDamageMonitor()
{
	if (!m_showDebugMonitor) return;

	// ウィンドウ設定
	const ImGuiWindowFlags windowFlags =
		ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings;
	SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
	SetNextWindowBgAlpha(0.85f);

	if (Begin("戦闘デバッグ", nullptr, windowFlags))
	{
		// ゲーム全体の情報
		Text("基礎ダメ: %.1f　反射倍率: %.2f",
			kBaseDamage, kReflectionMultiplier);
		Text("残り手数: %d", m_turn.GetRemainingShots());
		Separator();

		// 各GameObjectの情報
		for (const auto& pObject : m_objects)
		{
			if (!pObject) continue;

			// Colliderからオブジェクトの役割を取得
			auto* pCollider = Enabled<ColliderComponent>(*pObject);

			if (!pCollider) continue;

			const GameRole role = pCollider->GetConfig().role;
			// ボスのHP表示
			if (role == GameRole::Boss)
			{
				PushStyleColor(
					ImGuiCol_Text,
					ImVec4(0.8f, 0.5f, 1.0f, 1.0f)
				);

				auto* pHP = Enabled<HealthComponent>(*pObject);

				if (pHP)
				{
					Text("[BOSS] %s HP: %d / %d",
						pObject->GetName().c_str(),
						pHP->GetHP(),
						pHP->GetMaxHP()
					);
				}

				PopStyleColor();
				continue;
			}

			// プレイヤーと雑魚敵だけ表示
			if (role != GameRole::Player &&
				role != GameRole::Enemy)
				continue;

			// 反射回数のコンポーネントを取得
			auto* pCounter = Enabled<ReflectionCounterComponent>(*pObject);

			// 現在の反射回数
			const int reflectionCount =
				pCounter ? pCounter->GetCount() : 0;

			// 攻撃力計算用の強化値
			const int attackLevel =
				pCounter ? pCounter->GetAttackLevel() : 0;

			// 現在の基本攻撃力
			// ただし、敵がボスに攻撃したときの3倍補正は含まれない
			const int currentDamage =
				DamageFormula::Calculate(
					kBaseDamage,
					kReflectionMultiplier,
					attackLevel
				);

			// 保存済みの履歴を検索
			const auto statsIt =
				m_damageDebugStats.find(pObject.get());

			const DamageDebugStats* pStats =
				statsIt != m_damageDebugStats.end()
				? &statsIt->second
				: nullptr;

			const char* roleName =
				role == GameRole::Player
				? "PLAYER" : "ENEMY";
			const ImVec4 textColor =
				role == GameRole::Player
				? ImVec4(0.35f, 0.8f, 1.0f, 1.0f)
				: ImVec4(1.0f, 0.4f, 0.4f, 1.0f);
			PushStyleColor(ImGuiCol_Text, textColor);

			Text("[%s] %s",
				roleName,
				pObject->GetName().c_str()
			);
			Text("反射: %d　強化値: %d",
				reflectionCount, // 何回ぶつかったか
				attackLevel // どのぐらい攻撃力が育ったか
			);
			Text("基本攻撃力: %d",
				currentDamage // 現在の攻撃力
			);

			const float attackMultiplier =
				DamageFormula::GetAttackMultiplier(
					kBaseDamage, kReflectionMultiplier, attackLevel);
			Text("攻撃倍率: x%.2f", attackMultiplier);

			if (pStats)
			{
				Text(
					"直近: %d / 累計: %lld",
					pStats->lastAppliedDamage,
					pStats->totalAppliedDamage
				);

				/*Text("直近ダメージ: %d",
					pStats->lastAppliedDamage // 直前に何ダメージ与えたか
				);
				Text("累計ダメージ: %lld",
					pStats->totalAppliedDamage // 合計でどれだけ与えたか
				);
				Text("攻撃回数: %d",
					pStats->hitCount // 何回攻撃したか
				);
				Text("最後の攻撃対象: %s",
					pStats->lastTargetName.c_str() // 誰を攻撃したか
				);
				Text("攻撃時の反射: %d / 計算値: %d",
					pStats->lastReflectionCount, // 過去の攻撃が
					pStats->lastCalculateDamage  // どれぐらい強かったか
				);*/
			}
			else
			{
				TextUnformatted("まだ攻撃してません");
			}

			Separator();
			PopStyleColor();
		}
	}

	End();
}

void SceneGame::DrawMotionMonitor()
{
	if (!m_showDebugMonitor) return;

	// ウィンドウ設定
	const ImGuiWindowFlags windowFlags =
		ImGuiWindowFlags_AlwaysAutoResize |
		ImGuiWindowFlags_NoSavedSettings;
	SetNextWindowPos(ImVec2(220.0f, 0.0f), ImGuiCond_Always);
	SetNextWindowBgAlpha(0.85f);

	if (Begin("速度モニター", nullptr, windowFlags))
	{
		for (const auto& pObject : m_objects)
		{
			if (!pObject || !pObject->IsActive()) continue;

			auto* pCollider = Enabled<ColliderComponent>(*pObject);
			auto* pMotion = Enabled<BallMotionComponent>(*pObject);
			if (!pCollider || !pMotion) continue;

			const GameRole role = pCollider->GetConfig().role;
			if (pMotion)
			{
				if (role != GameRole::Player &&
					role != GameRole::Enemy)
					continue;

				const BoardVec2 velocity = pMotion->GetVelocity();
				const float currentSpeed =
					sqrt(velocity.x * velocity.x +
						velocity.z * velocity.z);

				const char* roleName =
					role == GameRole::Player
					? "PLAYER"
					: "ENEMY";

				const ImVec4 textColor =
					role == GameRole::Player
					? ImVec4(0.35f, 0.8f, 1.0f, 1.0f)
					: ImVec4(1.0f, 0.4f, 0.4f, 1.0f);

				PushStyleColor(ImGuiCol_Text, textColor);
				Text(
					"[%s] %s",
					roleName,
					pObject->GetName().c_str()
				);
				Text(
					"現在の移動速度: %.2f",
					currentSpeed
				);
				PopStyleColor();
				Separator();
			}
		}
	}

	End();
}
#endif

//引っ張っている間だけためているエフェクトを再生
void SceneGame::UpdateChargeEffekt()
{
	if (m_efkManager == nullptr || m_chargeEffect == nullptr)
	{
		return;
	}

	GameObject* pPlayer = Player(m_objects);
	auto* pInput = pPlayer ? Enabled<PlayerInputComponent>(*pPlayer) : nullptr;
	const bool charging = pInput && pInput->GetAim().dragging;
	
	//引っ張ってないなら止める
	if (!charging)
	{
		if (m_chargeHandle != -1)
		{
			m_efkManager->StopEffect(m_chargeHandle);
			m_chargeHandle = -1;
		}
		return;
	}

	const auto& pos = pPlayer->GetTransform().position;
	const float x = pos[0];
	const float y = pos[1];
	const float z = pos[2];

	//未再生、またはエフェクトが終わっていたら再生しなおす
	if (m_chargeHandle == -1 || !m_efkManager->Exists(m_chargeHandle))
	{
		m_chargeHandle = m_efkManager->Play(m_chargeEffect, x, y, z);
	}
	else
	{
		m_efkManager->SetLocation(m_chargeHandle, x, y, z);
	}

	//引力が向かうターゲット位置をプレイヤーにする
	m_efkManager->SetTargetLocation(m_chargeHandle, x, y, z);
}

//雑魚敵を倒した場所でエフェクトを再生する
void SceneGame::PlayEnemyDeadEffect(const GameObject& enemy)
{
	if (m_efkManager == nullptr || m_EnemyDeadEffect == nullptr)
	{
		return;
	}

	const auto& position = enemy.GetTransform().position;

	m_efkManager->Play(m_EnemyDeadEffect, position[0], position[1], position[2]);
}

//ボスを倒した場所でエフェクトを再生する
void SceneGame::PlayBossDeadEffect(const GameObject& Boss)
{
	// 再生に失敗した場合は無効なハンドルのままにする
	m_bossDeadHandle = -1;

	if (m_efkManager == nullptr || m_BossDeadEffect == nullptr)
	{
		return;
	}

	const auto& position = Boss.GetTransform().position;

	// 再生したエフェクトを後から確認できるようにする
	m_bossDeadHandle = m_efkManager->Play(
		m_BossDeadEffect,
		position[0],
		position[1] + 2.0f,
		position[2]
	);
}

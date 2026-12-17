#include "GameObjectFactory.h"

#include "Engine/Scene/GameObject.h"

#include "Game/Objects/Ground.h"
#include "Game/Objects/Goal.h"
#include "Game/Objects/PrimitiveObject.h"
#include "Game/Objects/FbxObject.h"

#include "Game/Components/ColliderComponent.h"
#include "Game/Components/BallMotionComponent.h"
#include "Game/Components/HealthComponent.h"
#include "Game/Components/ReflectionCounterComponent.h"
#include "Game/Components/ExplosionGimmickComponent.h"

#include <memory>

using namespace std;
using namespace DirectX;

unique_ptr<GameObject> GameObjectFactory::Create(
	const string& type)
{
	// Groundを生成
	if (type == "Ground")
	{
		return unique_ptr<GameObject>(new Ground());
	}

	// Goalを生成
	if (type == "Goal")
	{
		return unique_ptr<GameObject>(new Goal());
	}

	// 基本図形を生成
	if (type == "Primitive")
	{
		return unique_ptr<GameObject>(new PrimitiveObject());
	}

	// FBXモデルを生成
	if (type == "Fbx")
	{
		return unique_ptr<GameObject>(new FbxObject());
	}

	// 未対応の種類
	return nullptr;
}

string GameObjectFactory::GetTypeName(
	const GameObject& object)
{
	// Groundを取得
	if (dynamic_cast<const Ground*>(&object))
	{
		return "Ground";
	}

	// Goalを取得
	if (dynamic_cast<const Goal*>(&object))
	{
		return "Goal";
	}

	// Primitiveを取得
	if (dynamic_cast<const PrimitiveObject*>(&object))
	{
		return "Primitive";
	}

	// Fbxを取得
	if (dynamic_cast<const FbxObject*>(&object))
	{
		return "Fbx";
	}

	// 未対応の種類
	return "";
}

//========================================
// 雑魚敵の生成
//========================================
unique_ptr<GameObject> GameObjectFactory::CreateEnemy()
{
	// 雑魚敵の移動パラメータ
	constexpr float kEnemyMaxMoveDuration = 7.5f;
	constexpr float kEnemyStopSpeed = 0.05f;
	constexpr float kEnemyMaxSpeed = 100.0f;

	auto pEnemy = make_unique<FbxObject>();

	// FBXモデルを読み込む
	if (!pEnemy->SetModelPath(
		"Assets/Model/Enemy_Idle.fbx"))
	{
		return nullptr;
	}

	// オブジェクト名と色の設定
	pEnemy->SetName("Enemy");
	pEnemy->SetColor(XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));

	//====================================
	// Transformの初期設定
	//====================================

	auto& transform = pEnemy->GetTransform();

	transform.position[1] = 0.2f;

	transform.scale[0] = 0.4f;
	transform.scale[1] = 0.4f;
	transform.scale[2] = 0.4f;

	//====================================
	// アウトラインの初期設定
	//====================================

	pEnemy->SetOutlineEnabled(true);
	pEnemy->SetOutlineWidth(3);

	pEnemy->SetOutlineColor(
		XMFLOAT4(1.0f, 0.48f, 0.48f, 1.0f));

	//====================================
	// 当たり判定の初期設定
	//====================================

	ColliderConfig config;

	config.role = GameRole::Enemy;
	config.shape = ColliderShape::Sphere;
	config.radius = 0.7f;
	config.restitution = 1.0f;

	auto pCollider =
		make_unique<ColliderComponent>(pEnemy.get());

	pCollider->Configure(config);

	pEnemy->AddComponent(move(pCollider));

	//====================================
	// 移動処理の初期設定
	//====================================

	auto pMotion =
		make_unique<BallMotionComponent>(pEnemy.get());

	pMotion->Configure(
		kEnemyMaxMoveDuration,
		kEnemyStopSpeed,
		kEnemyMaxSpeed
	);

	pEnemy->AddComponent(move(pMotion));

	//====================================
	// 体力の初期設定
	//====================================

	auto pHealth =
		make_unique<HealthComponent>(pEnemy.get());

	pHealth->Reset(700);

	pEnemy->AddComponent(move(pHealth));

	//====================================
	// 反射回数・攻撃強化値の管理
	//====================================

	pEnemy->AddComponent(
		make_unique<ReflectionCounterComponent>(pEnemy.get())
	);

	// 初期Transformを保存する
	pEnemy->SaveInitialTransform();

	return pEnemy;
}

//========================================
// ギミックの生成
//========================================
unique_ptr<GameObject> GameObjectFactory::CreateGimmick()
{
	constexpr float kGimmickSize = 1.5f;
	constexpr float kGimmickHeight = 1.5f;

	// 仮の箱モデルを生成する
	auto pGimmick = make_unique<FbxObject>();

	// FBXモデルを読み込む
	if (!pGimmick->SetModelPath(
		"Assets/Model/Lava_Bomb.fbx"))
	{
		return nullptr;
	}

	// オブジェクト名と色の設定
	pGimmick->SetName("Explosion");
	pGimmick->SetColor(XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f));

	//====================================
	// 当たり判定の初期設定
	//====================================

	ColliderConfig config;

	config.role = GameRole::Wall;
	config.shape = ColliderShape::Box;

	config.halfExtent =
	{
		kGimmickSize * 0.5f,
		kGimmickSize * 0.5f
	};

	auto pCollider =
		make_unique<ColliderComponent>(pGimmick.get());

	pCollider->Configure(config);

	pGimmick->AddComponent(move(pCollider));

	//====================================
	// 爆発ギミックの機能を追加する
	//====================================

	pGimmick->AddComponent(
		make_unique<ExplosionGimmickComponent>(
			pGimmick.get()
		)
	);

	//====================================
	// Transformの初期設定
	//====================================

	auto& transform = pGimmick->GetTransform();

	transform.position[1] = 0.0f;

	transform.scale[0] = kGimmickSize;
	transform.scale[1] = kGimmickHeight;
	transform.scale[2] = kGimmickSize;

	pGimmick->SetName("Gimmick");

	pGimmick->SetColor(
		XMFLOAT4(1.0f, 0.45f, 0.1f, 1.0f));

	pGimmick->SaveInitialTransform();

	return pGimmick;
}

#ifdef _DEBUG
unique_ptr<GameObject> GameObjectFactory::CreateForEditor(
	const string& type)
{
	// まず基本状態で生成
	unique_ptr<GameObject> pObject = Create(type);

	if (!pObject) return nullptr;

	Transform& transform = pObject->GetTransform();

	if (type == "Ground")
	{
		transform.position[0] = 1.0f;

		transform.scale[0] = 1.00f;
		transform.scale[1] = 0.01f;
		transform.scale[2] = 1.00f;
	}
	else if (type == "Goal")
	{
		transform.position[0] = 1.0f;
		transform.position[1] = 1.0f;

		transform.scale[0] = 0.5f;
		transform.scale[1] = 0.5f;
		transform.scale[2] = 0.5f;
	}
	else if (type == "Primitive")
	{
		transform.position[0] = 0.0f;
		transform.position[1] = 1.0f;
		transform.position[2] = 0.0f;

		transform.scale[0] = 1.0f;
		transform.scale[1] = 1.0f;
		transform.scale[2] = 1.0f;
	}

	return pObject;
}
#endif
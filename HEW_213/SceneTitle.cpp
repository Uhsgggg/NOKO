#include "SceneTitle.h"
#include "Engine/Input/Input.h"
#include"Engine/Graphics/Sprite.h"


SceneTitle::SceneTitle()
	:m_pLogo(nullptr)
{
	m_pLogo = new Texture();
	if (FAILED(m_pLogo->Create("Assets/UI/Noko.png")))
	{
		MessageBox(NULL, "SceneTitle.cpp title", "Error", MB_OK);
	}
}

SceneTitle::~SceneTitle()
{
	if (m_pLogo)
	{
		delete m_pLogo;
		m_pLogo = nullptr;
	}
}

void SceneTitle::Update()
{
	//キー入力でシーン切り替え
	if (IsKeyTrigger(VK_RETURN))
	{

#ifdef _DEBUG
		SetNext(1);//１でゲームシーンへ
#endif
		
	}
}

void SceneTitle::Draw()
{
	//2Dの表示設定
	DirectX::XMFLOAT4X4 world;
	DirectX::XMFLOAT4X4 view;
	DirectX::XMFLOAT4X4 proj;
	//スプライトに設定するワールド/ビュー/プロジェクション行列を計算（フェード用に新しく設定）
		// ワールド行列
	DirectX::XMStoreFloat4x4(&world, DirectX::XMMatrixIdentity());
	// ビュー行列
	DirectX::XMStoreFloat4x4(&view, DirectX::XMMatrixIdentity());
	// プロジェクション行列
	DirectX::XMStoreFloat4x4(&proj, DirectX::XMMatrixOrthographicLH(1280.0f, 720.0f, 0.0f, 1.0f));

	//ロゴの表示設定
	Sprite::SetWorld(world);
	Sprite::SetView(view);
	Sprite::SetProjection(proj);
	Sprite::SetOffset({ 0.0f, 0.0f });
	Sprite::SetSize({ 1280.0f, 720.0f });
	Sprite::SetTexture(m_pLogo);
	Sprite::Draw();
}

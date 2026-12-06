#pragma once

#include "Engine/Scene/GameObject.h"
#include "Engine/Graphics/StaticFbxModel.h"
#include "Engine/Graphics/SkinnedFbxModel.h"

#include <DirectXMath.h>
#include <memory>
#include <string>
#include <map>

class FbxObject : public GameObject
{
public:
	FbxObject();
	~FbxObject() override = default;

	// 描画処理
	void Draw() override;

	// 複製処理
	std::unique_ptr<GameObject> Clone() const override;

	// 使用するFBXを変更する
	bool SetModelPath(const std::string& filePath);

	// 使用中のFBXパスを取得
	const std::string& GetModelPath() const;

	// SceneGameからカメラ行列を受け取る
	static void SetCameraMatrices(
		const DirectX::XMFLOAT4X4& view,
		const DirectX::XMFLOAT4X4& projection);

	// 輪郭線の有効・無効
	void SetOutlineEnabled(bool enabled)
	{
		m_outlineEnabled = enabled;
	}
	bool IsOutlineEnabled() const
	{
		return m_outlineEnabled;
	}

	// 輪郭線の色
	const DirectX::XMFLOAT4 GetOutlineColor() const
	{
		return m_outlineColor;
	}
	int GetOutlineWidth() const
	{
		return m_outlineWidth;
	}
	void SetOutlineColor(const DirectX::XMFLOAT4& color)
	{
		m_outlineColor = color;
		m_outlineColor.w = 1.0f;
	}
	void SetOutlineWidth(int pixels)
	{
		if (pixels < 1) pixels = 1;
		if (pixels > 8) pixels = 8;

		m_outlineWidth = pixels;
	}

	// 同じ骨格から作成したアニメーションFBXを登録する
	// モーションを登録
	bool AddAnimationClip(
		const std::string& name,
		const std::string& animationFbxPath);
	// 待機モーションなどを設定
	void SetDefaultAnimation(const std::string& name);
	// 指定したモーションを再生
	bool PlayAnimation(
		const std::string& name,
		bool loop,
		float speed = 1.0f,
		bool restart = false);
	// アニメーション時間を更新
	void UpdateAnimation(float deltaTime);
	bool IsAnimated() const 
	{
		return m_skinnedModel != nullptr;
	}
	const std::string& GetCurrentAnimation() const
	{
		return m_animator.GetCurrentClip();
	}
	const std::map<std::string, std::string>& GetAnimationClips() const
	{
		return m_animationFiles;
	}
	const std::string& GetDefaultAnimation() const
	{
		return m_defaultAnimation;
	}

	void DrawSilhouetteMask() const;

	// カメラから見たモデル外接矩形をスクリーン座標で取得
	// 画面外ならfalse。手前のクリップ面をまたぐ場合は
	// 画面全体を返して安全側に倒す。
	bool GetOutlineScreenRect(
		D3D11_RECT& result,
		UINT screenWidth,
		UINT screenHeight,
		int marginPixels) const;

private:
	// モデルファイルの場所
	std::string m_modelPath;

	// ModelManagerから取得した共有モデル
	std::shared_ptr<StaticFbxModel> m_model;

	// 同じFBXを使う複数オブジェクトでGPUモデルデータは共有する
	std::shared_ptr<SkinnedFbxModel> m_skinnedModel;
	// 再生状態と姿勢は各FbxObjectが個別に保持する
	SkinnedAnimator m_animator;
	// JSON保存用に、モーション名とファイルパスの対応を保持する
	std::map<std::string, std::string> m_animationFiles;
	std::string m_defaultAnimation;

	// 同じシーン内で共有のカメラ行列
	static DirectX::XMFLOAT4X4 s_view;
	static DirectX::XMFLOAT4X4 s_projection;

	// オブジェクトに輪郭線を付けるか
	bool m_outlineEnabled = false;

	// オブジェクト専用の輪郭色
	DirectX::XMFLOAT4 m_outlineColor =
		DirectX::XMFLOAT4(0.08f, 0.10f, 0.16f, 1.0f);

	// 輪郭の線幅
	int m_outlineWidth = 3;
};
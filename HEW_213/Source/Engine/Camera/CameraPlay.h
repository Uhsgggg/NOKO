//========================================
// タイトル・ゲーム中・リザルトで
// 共通使用する固定カメラ
//========================================

#pragma once

#include "Camera.h"

// ゲーム中に使用する固定カメラ
// マウスパララックス演出制御
class CameraPlay : public Camera
{
public:
	CameraPlay();
	~CameraPlay() override = default;

	// 毎フレーム、マウス位置に応じてカメラを更新する
	void Update() override;

	// カメラ本来の位置と注視点を設定する
	void SetPose(
		const DirectX::XMFLOAT3& position,
		const DirectX::XMFLOAT3& look
	);

	// ドラッグズームの有効状態を設定する
	void SetDragZoomActive(bool dragging);

	// 演出による移動を含まない、元のカメラ位置を取得する
	const DirectX::XMFLOAT3& GetPosition() const
	{
		return m_basePosition;
	}

	// 演出による移動を含まない、元の注視点を取得
	const DirectX::XMFLOAT3& GetLook() const
	{
		return m_baseLook;
	}

private:
	// カメラの元の位置と注視点に演出の移動量を加える
	void ApplyMouseParallax();

private:
	// ステージに設定されたカメラ本来の位置
	DirectX::XMFLOAT3 m_basePosition;
	// ステージに設定されたカメラ本来の注視点
	DirectX::XMFLOAT3 m_baseLook;
	// 補間後のカメラ左右移動量
	float m_parallaxHorizontal = 0.0f;
	// 補間後のカメラ上下移動量
	float m_parallaxVertical = 0.0f;
	// ズームする前の視野角
	float m_baseFovY = 0.0f;
	// 今ドラッグしているか
	bool m_dragZoomActive = false;

};
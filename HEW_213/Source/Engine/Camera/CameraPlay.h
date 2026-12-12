//========================================
// タイトル・ゲーム中・リザルトで
// 共通使用する固定カメラ
//========================================

#pragma once

#include "Camera.h"

// タイトル・ゲーム中・リザルトで共通使用する固定カメラ
// マウスパララックス・ドラッグズーム・カメラシェイクを管理する
class CameraPlay : public Camera
{
public:
	CameraPlay();
	~CameraPlay() override = default;

	// 毎フレームのカメラ更新
	void Update() override;

	// カメラ本来の位置と注視点を設定する
	void SetPose(
		const DirectX::XMFLOAT3& position,
		const DirectX::XMFLOAT3& look
	);

	// ドラッグズームを有効・無効にする
	void SetDragZoomActive(bool dragging);

	// 指定した強さと時間でカメラシェイクを開始する
	void StartShake(float amplitude, float durationSeconds);

	// 演出を含まない元のカメラ位置を取得する
	const DirectX::XMFLOAT3& GetPosition() const
	{
		return m_basePosition;
	}

	// 演出を含まない元の注視点を取得する
	const DirectX::XMFLOAT3& GetLook() const
	{
		return m_baseLook;
	}

private:
	// マウス位置に応じた移動量を更新する
	void UpdateMouseParallax(float deltaTime);

	// 時間経過に応じてシェイクを更新する
	void UpdateShake(float deltaTime);

	// パララックスとシェイクの移動量をカメラへ反映する
	void ApplyMouseParallax();

private:
	// カメラ本来の位置
	DirectX::XMFLOAT3 m_basePosition;
	// カメラ本来の注視点
	DirectX::XMFLOAT3 m_baseLook;
	// マウスパララックスの左右移動量
	float m_parallaxHorizontal = 0.0f;
	// マウスパララックスの上下移動量
	float m_parallaxVertical = 0.0f;
	// ドラッグズームを適用する前の視野角
	float m_baseFovY = 0.0f;
	// ドラッグズームが有効か
	bool m_dragZoomActive = false;
	// シェイクの最大振幅
	float m_shakeAmplitude = 0.0f;
	// シェイクの持続時間（秒）
	float m_shakeDuration = 0.0f;
	// シェイク開始からの経過時間（秒）
	float m_shakeElapsed = 0.0f;
	// 現在の左右方向のシェイク移動量
	float m_shakeHorizontal = 0.0f;
	// 現在の上下方向のシェイク移動量
	float m_shakeVertical = 0.0f;

};
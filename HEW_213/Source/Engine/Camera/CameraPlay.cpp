#include "CameraPlay.h"

#include <Windows.h>
#include <DirectXMath.h>
#include <cmath>

using namespace DirectX;
using namespace std;

namespace
{
	//========================================
	// マウスパララックスの設定
	//========================================

	// 左右方向の最大移動量
	constexpr float kMaxHorizontalOffset = 0.06f;
	// 上下方向の最大移動量
	constexpr float kMaxVerticalOffset = 0.06f;
	// マウスへの追従速度
	constexpr float kFollowSpeed = 4.0f;

	//========================================
	// ドラッグズームの設定
	//========================================

	// ドラッグ中に狭くする視野角（度）
	constexpr float kDragZoomDegrees = 0.5f;
	// ズームの追従速度
	constexpr float kZoomFollowSpeed = 6.0f;

	//========================================
	// カメラシェイクの設定
	//========================================

	// 左右方向の振動回数
	constexpr float kShakeHorizontalFrequency = 5.0f;
	// 上下方向の振動回数
	constexpr float kShakeVerticalFrequency = 8.0f;
	// 上下方向の振幅を左右より小さくする（はずでした）
	constexpr float kShakeVerticalRatio = 1.0f;

	//========================================
	// 値を-1～1の範囲に制限する
	//========================================

	float ClampMouseValue(float value)
	{
		if (value < -1.0f) return -1.0f;
		if (value >  1.0f) return  1.0f;
		return value;
	}
}

//========================================
// コンストラクタ
//========================================

CameraPlay::CameraPlay()
	: m_basePosition(0.0f, 14.9f, -8.0f)
	, m_baseLook(0.0f, 0.0f, 0.0f)
{
	// カメラの上方向を設定する
	m_up = XMFLOAT3(0.0f, 1.0f, 0.0f);

	// 元の視野角を保存する
	m_baseFovY = m_fovY;

	// 最初はドラッグズームを無効にする
	m_dragZoomActive = false;

	// 初期地位を描画用の変数へ反映する
	ApplyMouseParallax();
}

//========================================
// ドラッグズームの設定
//========================================
void CameraPlay::SetDragZoomActive(bool dragging)
{
	m_dragZoomActive = dragging;
}

//========================================
// カメラシェイクを開始
//========================================
void CameraPlay::StartShake(float amplitude, float durationSeconds)
{
	if (amplitude <= 0.0f || durationSeconds <= 0.0f) return;

	// シェイクの強さと持続時間を保存する
	m_shakeAmplitude = amplitude;
	m_shakeDuration = durationSeconds;

	// 経過時間を最初から数えなおす
	m_shakeElapsed = 0.0f;

	// 前回のシェイク移動量を引き継がない
	m_shakeHorizontal = 0.0f;
	m_shakeVertical = 0.0f;
}

//========================================
// 毎フレームのカメラ更新
//========================================
void CameraPlay::Update()
{
	// 1フレームの経過時間を秒単位で求める
	const float deltaTime = 1.0f / FPS;

	//========================================
	// ドラッグズーム
	//========================================

	// ドラッグ中の目標視野角を求める
	const float zoomFovY =
		m_baseFovY - XMConvertToRadians(kDragZoomDegrees);

	// ドラッグ中なら拡大し、解除したら元へ戻す
	const float targetFovY = m_dragZoomActive 
		? zoomFovY 
		: m_baseFovY;

	// ズームの補間率を計算する
	const float zoomInterpolation =
		1.0f - expf(-kZoomFollowSpeed * deltaTime);

	// 現在の視野角を目標へ滑らかに近づける
	m_fovY += (targetFovY - m_fovY) * zoomInterpolation;

	//========================================
	// マウスパララックス
	//========================================

	// マウス位置に応じた移動量を更新する
	UpdateMouseParallax(deltaTime);

	//========================================
	// カメラシェイク
	//========================================
	
	// シェイクの経過時間と移動量を更新する
	UpdateShake(deltaTime);

	//========================================
	// すべての位置演出を合成する
	//========================================

	// 元のカメラ位置へ各演出の移動量を加える
	ApplyMouseParallax();
}

//========================================
// マウスパララックスの更新
//========================================
void CameraPlay::UpdateMouseParallax(float deltaTime)
{
	// 現在のマウス座標を取得する
	POINT mousePosition = {};

	if (!GetCursorPos(&mousePosition)) return;

	// ゲームウィンドウがあるモニターを取得する
	HMONITOR monitor = MonitorFromWindow(
		GetActiveWindow(), MONITOR_DEFAULTTOPRIMARY
	);

	MONITORINFO monitorInfo = {};
	monitorInfo.cbSize = sizeof(MONITORINFO);

	if (!GetMonitorInfo(monitor, &monitorInfo)) return;

	// モニターの幅と高さを求める
	const float screenWidth = static_cast<float>(
		monitorInfo.rcMonitor.right -
		monitorInfo.rcMonitor.left
		);
	const float screenHeight = static_cast<float>(
		monitorInfo.rcMonitor.bottom -
		monitorInfo.rcMonitor.top
		);

	// ゼロ除算を防ぐ
	if (screenWidth <= 0.0f || screenHeight <= 0.0f) return;

	//========================================
	// マウス座標を-1～1に正規化する
	//========================================

	// マウスの左右位置
	float mouseX = static_cast<float>(
		mousePosition.x - monitorInfo.rcMonitor.left
		) / screenWidth;
	// マウスの上下位置
	float mouseY = static_cast<float>(
		mousePosition.y - monitorInfo.rcMonitor.top
		) / screenHeight;

	// 0～1を-1～1に変換する
	mouseX = mouseX * 2.0f - 1.0f;
	mouseY = mouseY * 2.0f - 1.0f;

	// 範囲外に出ても最大移動量を超えないようにする
	mouseX = ClampMouseValue(mouseX);
	mouseY = ClampMouseValue(mouseY);

	//========================================
	// 目標移動量を求める
	//========================================

	// マウスが右へ行くほどカメラを右へ移動する
	const float targetHorizontal =
		mouseX * kMaxHorizontalOffset;

	// Windowsでは下方向が正なので反転する
	const float targetVertical =
		-mouseY * kMaxVerticalOffset;

	//========================================
	// 補間によって滑らかに追従させる
	//========================================
	// 線形補間（Lerp）、ｔは補間率
	// 新しい値＝現在地 ＋（目標値－現在地）×ｔ

	// フレームごとの補間率を計算する
	const float interpolation =
		1.0f - expf(-kFollowSpeed * deltaTime);

	// 左右の移動量を補間する
	m_parallaxHorizontal +=
		(targetHorizontal - m_parallaxHorizontal) * interpolation;
	m_parallaxVertical +=
		(targetVertical - m_parallaxVertical) * interpolation;
}

//========================================
// カメラシェイクの更新
//========================================
void CameraPlay::UpdateShake(float deltaTime)
{
	// シェイクが実行されていない場合
	if (m_shakeDuration <= 0.0f)
	{
		m_shakeHorizontal = 0.0f;
		m_shakeVertical = 0.0f;
		return;
	}

	// 経過時間を進める
	m_shakeElapsed += deltaTime;

	//========================================
	// 持続時間を超えたらシェイクを終了する
	//========================================

	if (m_shakeElapsed >= m_shakeDuration)
	{
		// 時間管理を初期化する
		m_shakeElapsed = 0.0f;
		m_shakeDuration = 0.0f;
		m_shakeAmplitude = 0.0f;

		// 移動量をゼロへ戻す
		m_shakeHorizontal = 0.0f;
		m_shakeVertical = 0.0f;

		return;
	}

	//========================================
	// 時間とともに振動を弱くする
	//========================================

	// シェイク全体の進行率（0～1）
	const float progress = m_shakeElapsed / m_shakeDuration;

	// 終了に近づくほど減衰する
	const float remaining = 1.0f - progress;

	// 二乗して、後半の振動をさらに小さくする
	const float attenuation = remaining * remaining;

	//========================================
	// 左右方向の振動
	//========================================

	m_shakeHorizontal = sinf(
		XM_2PI *
		kShakeHorizontalFrequency *
		m_shakeElapsed
	) * 
	m_shakeAmplitude *
	attenuation;

	//========================================
	// 上下方向の振動
	//========================================

	m_shakeVertical = sinf(
		XM_2PI *
		kShakeVerticalFrequency *
		m_shakeElapsed
	) *
	m_shakeAmplitude *
	kShakeVerticalRatio *
	attenuation;
}

//========================================
// カメラ本来の位置と注視点を設定する
//========================================
void CameraPlay::SetPose(
	const XMFLOAT3& position,
	const XMFLOAT3& look)
{
	// 演出を含まない元の位置と注視点を保存する
	m_basePosition = position;
	m_baseLook = look;

	// 現在の演出を反映して描画位置を更新する
	ApplyMouseParallax();
}

//========================================
// パララックスとシェイクをカメラへ反映する
//========================================
void CameraPlay::ApplyMouseParallax()
{
	//========================================
    // カメラの基本方向を求める
    //========================================

	XMVECTOR position = XMLoadFloat3(&m_basePosition);
	XMVECTOR look = XMLoadFloat3(&m_baseLook);

	// カメラから注視点へ向かう方向
	XMVECTOR forward = XMVectorSubtract(look, position);

	// カメラ方向が求められない場合
	if (XMVectorGetX(XMVector3LengthSq(forward)) < 0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	forward = XMVector3Normalize(forward);

	// ワールドの上方向
	XMVECTOR worldUp = XMLoadFloat3(&m_up);

	// カメラの右方向
	XMVECTOR right = XMVector3Cross(worldUp, forward);

	// 右方向が求められない場合
	if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	right = XMVector3Normalize(right);

	// カメラの上方向
	XMVECTOR cameraUp = XMVector3Cross(forward, right);

	cameraUp = XMVector3Normalize(cameraUp);

	//========================================
	// パララックスとシェイクを合成する
	//========================================

	// 左右方向の移動量を合計する
	const float horizontal =
		m_parallaxHorizontal + m_shakeHorizontal;

	// 上下方向の移動量を合計する
	const float vertical =
		m_parallaxVertical + m_shakeVertical;

	// 左右方向の移動量
	XMVECTOR horizontalOffset =
		XMVectorScale(right, horizontal);

	// 上下方向の移動量
	XMVECTOR verticalOffset =
		XMVectorScale(cameraUp, vertical);

	// 左右と上下の移動量を合成する
	XMVECTOR offset =
		XMVectorAdd(horizontalOffset, verticalOffset);

	//========================================
	// カメラ位置と注視点を平行移動する
	//========================================

	XMVECTOR finalPosition = XMVectorAdd(position, offset);
	XMVECTOR finalLook = XMVectorAdd(look, offset);

	// 描画に使用するカメラ座標へ反映する
	XMStoreFloat3(&m_pos, finalPosition);
	XMStoreFloat3(&m_look, finalLook);
}
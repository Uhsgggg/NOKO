#include "CameraPlay.h"

#include <Windows.h>
#include <DirectXMath.h>
#include <cmath>

using namespace DirectX;
using namespace std;

namespace
{
	//========================================
	// マウス追従カメラの調整項目
	//========================================

	// 左右方向の最大移動量（ワールド単位）
	constexpr float kMaxHorizontalOffset = 0.06f;
	// 上下方向の最大移動量（ワールド単位）
	constexpr float kMaxVerticalOffset = 0.06f;
	// マウスに追従する速さ。数値が小さいほどゆっくり追従する
	constexpr float kFollowSpeed = 4.0f;

	//========================================
	// ドラッグズームの設定
	//========================================

	// ドラッグ中に狭くする視野角（度）
	constexpr float kDragZoomDegrees = 0.5f;

	// ズームが目標に近づく速さ
	constexpr float kZoomFollowSpeed = 6.0f;

	// 値を-1～1の範囲に制限する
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

	// 親クラスで設定された元の視野角を保存する
	m_baseFovY = m_fovY;

	// 初期状態ではドラッグズームを無効にする
	m_dragZoomActive = false;

	// 最初は演出による移動を加えずに設定する
	ApplyMouseParallax();
}

//========================================
// ドラッグズームの状態を設定する
//========================================
void CameraPlay::SetDragZoomActive(bool dragging)
{
	// 現在のドラッグ状態を保存する
	m_dragZoomActive = dragging;
}

//========================================
// 毎フレームのカメラ更新
//========================================

void CameraPlay::Update()
{
	//========================================
	// ドラッグズーム
	//========================================

	// 1フレームに経過する秒数
	const float deltaTime = 1.0f / FPS;

	// 元の視野角からズーム時の視野角を求める
	const float zoomFovY =
		m_baseFovY - XMConvertToRadians(kDragZoomDegrees);

	// ドラッグしていればズーム、していなければ元に戻す
	const float targetFovY = m_dragZoomActive 
		? zoomFovY 
		: m_baseFovY;

	// フレームレートを考慮した補間率
	const float zoomInterpolation =
		1.0f - expf(-kZoomFollowSpeed * deltaTime);

	// 現在の視野角を目標の視野角へ近づける
	m_fovY += (targetFovY - m_fovY) * zoomInterpolation;

	//========================================
	// マウスパララックス
	//========================================

	// 現在のマウス座標をデスクトップ座標で取得する
	POINT mousePosition = {};

	if (!GetCursorPos(&mousePosition)) return;

	//========================================
	// ウィンドウがあるモニターの範囲を取得
	//========================================

	// ゲームウィンドウが属するモニターを取得する
	// ウィンドウを取得できない場合はメインモニターを使用
	HMONITOR monitor = MonitorFromWindow(
		GetActiveWindow(), MONITOR_DEFAULTTOPRIMARY
	);

	MONITORINFO monitorInfo = {};
	monitorInfo.cbSize = sizeof(MONITORINFO);

	if (!GetMonitorInfo(monitor, &monitorInfo)) return;

	// モニターの幅と高さ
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
	// パララックスの目標移動量
	//========================================

	// マウスが右へ行くほどカメラを右へ移動する
	const float targetHorizontal =
		mouseX * kMaxHorizontalOffset;

	// WindowsのY座標は下方向が正なので反転する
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

	// 補間後の位置をカメラに反映する
	ApplyMouseParallax();
}

//========================================
// カメラ本来の位置と注視点を設定する
//========================================
void CameraPlay::SetPose(
	const XMFLOAT3& position,
	const XMFLOAT3& look)
{
	// 演出前の位置と注視点を保存する
	m_basePosition = position;
	m_baseLook = look;

	// 現在のパララックス移動量を反映する
	ApplyMouseParallax();
}

//========================================
// マウス追従の移動量をカメラに反映する
//========================================
void CameraPlay::ApplyMouseParallax()
{
	// カメラ本来の位置と注視点
	XMVECTOR position = XMLoadFloat3(&m_basePosition);
	XMVECTOR look = XMLoadFloat3(&m_baseLook);

	// カメラから注視点へ向かう方向
	XMVECTOR forward = XMVectorSubtract(look, position);

	// 方向が求められない場合は元の位置を使用する
	if (XMVectorGetX(XMVector3LengthSq(forward)) < 0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	// 前方向を正規化する
	forward = XMVector3Normalize(forward);

	// ワールドの上方向
	XMVECTOR worldUp = XMLoadFloat3(&m_up);

	// カメラの右方向を求める
	XMVECTOR right = XMVector3Cross(worldUp, forward);

	if (XMVectorGetX(XMVector3LengthSq(right)) < 0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	// 右方向を正規化する
	right = XMVector3Normalize(right);

	// カメラの上方向を求める
	XMVECTOR cameraUp = XMVector3Cross(forward, right);

	cameraUp = XMVector3Normalize(cameraUp);

	// 左右方向の移動量
	XMVECTOR horizontalOffset =
		XMVectorScale(right, m_parallaxHorizontal);

	// 上下方向の移動量
	XMVECTOR verticalOffset =
		XMVectorScale(cameraUp, m_parallaxVertical);

	// 左右と上下の移動量を合成する
	XMVECTOR offset =
		XMVectorAdd(horizontalOffset, verticalOffset);

	// カメラ位置と注視点を同じ量だけ移動する
	XMVECTOR finalPosition =
		XMVectorAdd(position, offset);

	XMVECTOR finalLook =
		XMVectorAdd(look, offset);

	// 描画用のカメラ座標を更新する
	XMStoreFloat3(&m_pos, finalPosition);
	XMStoreFloat3(&m_look, finalLook);
}
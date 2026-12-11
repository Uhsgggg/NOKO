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
	constexpr float kMaxHorizontalOffset = 0.12f;
	// 上下方向の最大移動量（ワールド単位）
	constexpr float kMaxVerticalOffset = 0.06f;
	// カメラがマウスに追いつく速さ
	// 数値が小さいほどゆっくり追従する
	constexpr float kFollowSpeed = 4.0f;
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

	// 最初は演出による移動を加えずに設定する
	ApplyMouseParallax();
}

//========================================
// 毎フレームのカメラ更新
//========================================

void CameraPlay::Update()
{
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
	// マウス座標を-1～1に変換する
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
	// カメラの目標移動量を求める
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

	// NOKOの更新間隔を秒単位で取得する
	const float deltaTime = 1.0f / FPS;

	// フレームごとの補間率を計算する
	const float interpolation =
		1.0f - expf(-kFollowSpeed * deltaTime);

	// 現在位置から目標位置へ少しずつ近づける
	m_parallaxHorizontal +=
		(targetHorizontal - m_parallaxHorizontal) * interpolation;
	m_parallaxVertical +=
		(targetVertical - m_parallaxVertical) * interpolation;

	// 計算結果を実際のカメラ座標へ反映する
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

	// 現在の演出用移動量を加えて描画位置を更新する
	ApplyMouseParallax();
}

//========================================
// マウス追従の移動量をカメラに反映する
//========================================
void CameraPlay::ApplyMouseParallax()
{
	//========================================
	// カメラの前方向を求める
	//========================================

	XMVECTOR position = XMLoadFloat3(&m_basePosition);
	XMVECTOR look = XMLoadFloat3(&m_baseLook);

	// カメラ位置から注視点へ向かう方向
	XMVECTOR forward = XMVectorSubtract(look, position);

	// 前方向が求められない場合は演出を適用しない
	if (XMVectorGetX(XMVector3LengthSq(forward)) < 0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	// 前方向の長さを正規化する
	forward = XMVector3Normalize(forward);

	//========================================
	// カメラの右方向を求める
	//========================================

	// ワールドの上方向
	XMVECTOR worldUp = XMLoadFloat3(&m_up);

	// 外積からカメラの右方向を計算する
	XMVECTOR right = XMVector3Cross(worldUp, forward);

	// 真上・真下を向いていて右方向が求められない場合
	if (XMVectorGetX(XMVector3LengthSq(right)) <
		0.000001f)
	{
		m_pos = m_basePosition;
		m_look = m_baseLook;
		return;
	}

	// 右方向の長さを1にする
	right = XMVector3Normalize(right);

	//========================================
	// カメラの上方向を求める
	//========================================

	// カメラの向きに対して垂直な上方向
	XMVECTOR cameraUp = XMVector3Cross(forward, right);

	cameraUp = XMVector3Normalize(cameraUp);

	//========================================
	// 左右・上下の移動量を合成する
	//========================================

	// 左右方向の移動量
	XMVECTOR horizontalOffset =
		XMVectorScale(right, m_parallaxHorizontal);

	// 上下方向の移動量
	XMVECTOR verticalOffset =
		XMVectorScale(cameraUp, m_parallaxVertical);

	// 2つの移動量を加算する
	XMVECTOR offset =
		XMVectorAdd(horizontalOffset, verticalOffset);

	//========================================
	// カメラ位置と注視点を同じ量だけ移動
	//========================================

	// 元の位置へ演出の移動量を加える
	XMVECTOR finalPosition =
		XMVectorAdd(position, offset);

	// 注視点にも同じ移動量を加える
	XMVECTOR finalLook =
		XMVectorAdd(look, offset);

	// 最終座標を描画用の変数へ保存する
	XMStoreFloat3(&m_pos, finalPosition);
	XMStoreFloat3(&m_look, finalLook);
}
#pragma once

#include "Game/Systems/GameTypes.h"

#include <Windows.h>

class Camera;

// マウスの相対移動量をXZ平面のドラッグ座標に変換する
class BoardPointer
{
public:
	static bool RegisterMouse(HWND hWnd);
	static void ReceiveRawInput(LPARAM lParam);
	static void CancelRawInput();

	// 発射可能なフレームで1回だけ呼ぶ
	PointerFrame BuildFrame(Camera& camera);

	// 発射せずに中断し、左ボタンが離されるまで再ドラッグを抑制する
	void Reset();

private:
	bool m_bDragging = false;
	bool m_bWaitForRelease = true;
	BoardVec2 m_point;
	BoardVec2 m_right;
};


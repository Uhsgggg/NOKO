//========================================//
// 
// HudRenderer.h
// 
// HudPresenterが返す表示データを
// Spriteで描く処理
// 
//========================================//
#pragma once
#include "Game/Systems/GameTypes.h"
#include "Engine/Graphics/DirectX/Texture.h"
#include "HudLayout.h"
#include <string>
#include <vector>

// 画面上のピクセル座標。既に座標変換済みなので再変換しない
struct HudAimScreen
{
	bool showMarker = false;
	bool showArrow = false;
	ClientPoint marker; // ドラッグ開始地点
	ClientPoint start;  // 矢印の始点
	ClientPoint end;    // 矢印の終点
};

struct HudDamageNumber
{
	ClientPoint position;
	int damage = 0;
	float alpha = 1.0f;
};

class HudRenderer
{
public:
	HudRenderer() = default;
	HudRenderer(const HudRenderer&) = delete;
	HudRenderer& operator=(const HudRenderer&) = delete;

	bool Initialize();
	
	// HUD全体を描画する（従来の呼び出しも維持する）
	void Draw(const HudView& view, bool hasBoss, int result);
	void Draw(const HudView& view, bool hasBoss, int result,
		const HudAimScreen& aim);
	// タイトルシーン用：ロゴと開始案内を描画する
	void DrawTitle();
	// リザルトシーン用：1は勝利、2は敗北。再挑戦案内、残りの手数を表示する
	void DrawResult(int result, int remainingShots);
	// 来週用：投影済みのダメージ数値を描画する
	void DrawDamageNumbers(const std::vector<HudDamageNumber>& numbers);

private:
	// 基準画面の拡大率と中央寄せ位置を更新する
	bool UpdateLayout(float screenWidth, float screenHeight);
	// 指定されたアンカーを基準に、画面座標へ変換する
	ClientPoint GetAnchoredPosition(float x,float y, HudAnchor anchor) const;
	// 勝敗表示の共通処理。2D描画の準備後に呼び出す
	void DrawResultParts(int result);
	// 黒野の課題：始点マーカーと矢印画像を描画する
	void DrawAim(const HudAimScreen& aim, float displayScale);
	// レイアウト設定から画像を切り出す。ratioはHPバーなどの表示割合
	void DrawPart(const HudPart& part, float ratio = 1.0f);
	// 画像内の切り取り矩形と画面上の表示矩形を個別に指定する
	void DrawRegion(
		Texture* pTexture, const HudRect& destination,
		const HudRect& source, float alpha = 1.0f,
		float rotationAngle = 0.0f);
	// 数字列の中心X・上端Y・表示倍率・色別設定を指定して描画する
	void DrawNumber(
		const std::string& text, float x, float y,
		float scale, const HudNumberStyle& numberStyle,
		float alpha = 1.0f);

private:
	Texture m_atlas; // 全UI共通のスプライトシート
	bool m_ready = false;
	float m_displayScale = 1.0f;
	float m_originX = 0.0f;
	float m_originY = 0.0f;
};

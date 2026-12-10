//========================================//
// 
// HudRenderer.cpp
// 
// HudPresenterが返す表示データを
// Spriteで描く処理
// 
//========================================//
#include "HudRenderer.h"

#include "Game/UI/ScopedSpritePass.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;
using namespace std;

namespace
{
	// 透明度・HP割合などを0～1に制限する
	float ClampUnitRatio(float ratio)
	{
		if (!isfinite(ratio))
		{
			return 0.0f;
		}

		return (max)(0.0f, (min)(1.0f, ratio));
	}

	// 座標とサイズが有限であり、幅・高さが正であることを確認する
	bool IsValidRectangle(const HudRect& rectangle)
	{
		return isfinite(rectangle.x) && isfinite(rectangle.y) &&
			isfinite(rectangle.width) && isfinite(rectangle.height) &&
			rectangle.width > 0.0f && rectangle.height > 0.0f;
	}
}

bool HudRenderer::Initialize()
{
	if (m_ready) return true;
	if (!GetDevice()) return false;
	if (!m_atlas.GetResource() &&
		FAILED(m_atlas.Create(HudLayout::Atlas)))
	{
		return false;
	}
	m_ready = true;
	return true;
}

bool HudRenderer::UpdateLayout(float screenWidth, float screenHeight)
{
	// 初期化状態と描画領域の有効性を確認する
	if (!m_ready ||
		!isfinite(screenWidth) || !isfinite(screenHeight) ||
		screenWidth <= 0.0f || screenHeight <= 0.0f)
	{
		return false;
	}

	// UI画像の縦横比を維持するため、
	// 横方向と縦方向の拡大率のうち、小さい方を使用する
	m_displayScale = (min)(screenWidth / HudLayout::Width,
						   screenHeight / HudLayout::Height);
	// 拡大後の基準画面と実際の描画領域との差を求める
	// アンカーによる座標補正に使用するため、余白の半分を保持する
	m_originX = 
		(screenWidth - HudLayout::Width * m_displayScale) * 0.5f;
	m_originY = 
		(screenHeight - HudLayout::Height * m_displayScale) * 0.5f;

	return true;
}

//========================================
// アンカーを基準とした画面座標の取得
//
// x, y   : 基準解像度上での座標
// anchor : UIの配置基準
//
// 戻り値 : 実際の描画領域に合わせた座標
//========================================
ClientPoint HudRenderer::GetAnchoredPosition(
		float x, float y, HudAnchor anchor) const
{
	// アンカーによって加算する余白を管理する
	float offsetX = 0.0f;
	float offsetY = 0.0f;

	// UIの基準位置に合わせて余白を設定する
	switch (anchor)
	{
	case HudAnchor::TopLeft:

		offsetX = 0.0f;
		offsetY = 0.0f;
		break;

	case HudAnchor::TopCenter:

		offsetX = m_originX;
		offsetY = 0.0f;
		break;

	case HudAnchor::TopRight:

		offsetX = m_originX * 2.0f;
		offsetY = 0.0f;
		break;

	case HudAnchor::MiddleLeft:

		offsetX = 0.0f;
		offsetY = m_originY;
		break;

	case HudAnchor::Center:

		offsetX = m_originX;
		offsetY = m_originY;
		break;

	case HudAnchor::MiddleRight:

		offsetX = m_originX * 2.0f;
		offsetY = m_originY;
		break;

	case HudAnchor::BottomLeft:

		offsetX = 0.0f;
		offsetY = m_originY * 2.0f;
		break;

	case HudAnchor::BottomCenter:

		offsetX = m_originX;
		offsetY = m_originY * 2.0f;
		break;

	case HudAnchor::BottomRight:

		offsetX = m_originX * 2.0f;
		offsetY = m_originY * 2.0f;
		break;

	default:

		// 未定義のアンカーは中央を基準とする
		offsetX = m_originX;
		offsetY = m_originY;
		break;
	}

	// 基準解像度上の座標を拡大・縮小する
	const float screenX = x * m_displayScale + offsetX;

	const float screenY = y * m_displayScale + offsetY;

	// 実際の画面座標を返す
	return { screenX, screenY };
}

void HudRenderer::Draw(const HudView& view, bool hasBoss, int result)
{
	Draw(view, hasBoss, result, HudAimScreen{});
}

//========================================
// ゲームプレイ中のHUD全体を描画する
//========================================
void HudRenderer::Draw(const HudView& view, bool hasBoss, int result,
					   const HudAimScreen& aim)
{
	// 現在の描画領域のサイズを取得する。
	const float screenWidth =
		static_cast<float>(GetRenderWidth());

	const float screenHeight =
		static_cast<float>(GetRenderHeight());

	// 描画可能な状態であるか確認する。
	if (!m_ready ||
		screenWidth <= 0.0f ||
		screenHeight <= 0.0f)
	{
		return;
	}

	// 現在の画面サイズに合わせてレイアウトを更新する。
	if (!UpdateLayout(screenWidth, screenHeight))
	{
		return;
	}

	// 2D画像を描画するための描画設定を行う。
	ScopedSpritePass spritePass(screenWidth, screenHeight);

	if (!spritePass.IsValid())
	{
		return;
	}

	//========================================
	// 始点マーカー・矢印
	//========================================

	DrawAim(aim, m_displayScale);

	//========================================
	// ボスHPバー
	//========================================

	if (hasBoss)
	{
		// HPバーの背景を描画する。
		DrawPart(HudLayout::BossFrame);

		// 現在のHP割合に合わせてゲージを描画する。
		DrawPart(HudLayout::BossFill, view.bossRatio);

		// ボスアイコンを描画する。
		DrawPart(HudLayout::BossIcon);
	}

	//========================================
	// ゲームプレイ中の各UI
	//========================================

	DrawPart(HudLayout::NextWave);
	DrawPart(HudLayout::Shots);
	DrawPart(HudLayout::Retry);

	//========================================
	// 敵追加UIの数字
	//========================================

	// パネルの左上から数字の表示位置を計算する
	const float nextWaveNumberX =
		HudLayout::NextWave.destination.x +
		HudLayout::NextNumberOffsetX;

	const float nextWaveNumberY =
		HudLayout::NextWave.destination.y +
		HudLayout::NextNumberOffsetY;

	// パネルと同じアンカーを使用して、
	// 数字の座標を実際の画面座標へ変換する
	const ClientPoint nextWaveNumberPosition =
		GetAnchoredPosition(
			nextWaveNumberX,
			nextWaveNumberY,
			HudLayout::NextWave.anchor
		);

	// 敵追加までの手数を描画する
	DrawNumber(
		view.shotsUntilNextWaveText,
		nextWaveNumberPosition.x,
		nextWaveNumberPosition.y,
		m_displayScale,
		HudLayout::NormalNumbers
	);

	//========================================
	// 残り手数UIの数字
	//========================================

	// パネルの左上から数字の表示位置を計算する
	const float remainingShotsNumberX =
		HudLayout::Shots.destination.x +
		HudLayout::ShotsNumberOffsetX;

	const float remainingShotsNumberY =
		HudLayout::Shots.destination.y +
		HudLayout::ShotsNumberOffsetY;

	// パネルと同じアンカーを使用して、
	// 数字の座標を実際の画面座標へ変換する
	const ClientPoint remainingShotsNumberPosition =
		GetAnchoredPosition(
			remainingShotsNumberX,
			remainingShotsNumberY,
			HudLayout::Shots.anchor
		);

	// 残り手数を描画する
	DrawNumber(
		view.shotsText,
		remainingShotsNumberPosition.x,
		remainingShotsNumberPosition.y,
		m_displayScale,
		HudLayout::NormalNumbers
	);

	//========================================
	// 勝敗表示
	//========================================

	DrawResultParts(result);
}

void HudRenderer::DrawTitle()
{
	const float screenWidth = static_cast<float>(GetRenderWidth());
	const float screenHeight = static_cast<float>(GetRenderHeight());
	if (!UpdateLayout(screenWidth, screenHeight))
	{
		return;
	}

	ScopedSpritePass spritePass(screenWidth, screenHeight);
	if (!spritePass.IsValid())
	{
		return;
	}

	DrawPart(HudLayout::TitleLogo);
	DrawPart(HudLayout::StartMessage);
}

void HudRenderer::DrawResult(int result, int remainingShots)
{
	const float screenWidth = static_cast<float>(GetRenderWidth());
	const float screenHeight = static_cast<float>(GetRenderHeight());
	if (!UpdateLayout(screenWidth, screenHeight))
	{
		return;
	}

	ScopedSpritePass spritePass(screenWidth, screenHeight);
	if (!spritePass.IsValid())
	{
		return;
	}
	// 勝敗が決まっていない場合は描画しない
	if (result != 1 && result != 2)
	{
		return;
	}

	//========================================
	// 勝敗・再挑戦案内の描画
	//========================================

	DrawResultParts(result);

	//========================================
	// 残り手数UIの描画
	//========================================

	DrawPart(HudLayout::Shots);

	// パネルの左上から数字の表示位置を計算する
	const float remainingShotsNumberX =
		HudLayout::Shots.destination.x +
		HudLayout::ShotsNumberOffsetX;

	const float remainingShotsNumberY =
		HudLayout::Shots.destination.y +
		HudLayout::ShotsNumberOffsetY;

	// パネルと同じアンカーを使用して、
	// 数字の座標を実際の画面座標へ変換する
	const ClientPoint remainingShotsNumberPosition =
		GetAnchoredPosition(
			remainingShotsNumberX,
			remainingShotsNumberY,
			HudLayout::Shots.anchor
		);

	// 残り手数を文字列に変換する
	const string remainingShotsText =
		to_string(remainingShots);

	// 残り手数の数字を描画する
	DrawNumber(
		remainingShotsText,
		remainingShotsNumberPosition.x,
		remainingShotsNumberPosition.y,
		m_displayScale,
		HudLayout::NormalNumbers
	);
}

void HudRenderer::DrawResultParts(int result)
{
	// SceneGameplay.cppの勝敗番号を利用する
	constexpr int ClearResult = 1;
	constexpr int GameOverResult = 2;
	if (result == ClearResult)
	{
		DrawPart(HudLayout::Clear);
	}
	else if (result == GameOverResult)
	{
		DrawPart(HudLayout::GameOver);
	}
	else
	{
		// ゲーム進行中や未定義の値では表示しない
		return;
	}

	DrawPart(HudLayout::ReplayMessage);
}

//========================================
// レイアウト設定に従ってUI画像を描画する
//
// part  : 描画するUI画像の設定
// ratio : HPバーなどの表示割合
//========================================
void HudRenderer::DrawPart(const HudPart& part, float ratio)
{
	// 表示割合を0～1の範囲に制限する
	const float displayRatio = ClampUnitRatio(ratio);

	// スプライトシート内の切り取り範囲を取得する
	const HudRect& sourceRectangle = part.source;

	// 基準解像度上の表示範囲を取得する
	const HudRect& destinationRectangle = part.destination;

	// HPバーなどの表示割合が0の場合は描画しない
	if (displayRatio <= 0.0f) return;

	// 指定されたアンカーに従って画面座標を取得する
	const ClientPoint screenPosition = GetAnchoredPosition(
		destinationRectangle.x,
		destinationRectangle.y,
		part.anchor
	);

	// HPバーの表示割合に応じて、
	// スプライトシートの切り取り幅を変更する
	const HudRect clippedSource =
	{
		sourceRectangle.x,
		sourceRectangle.y,
		sourceRectangle.width * displayRatio,
		sourceRectangle.height
	};

	// 現在の描画領域に合わせた表示範囲を設定する
	const HudRect screenDestination =
	{
		screenPosition.x,
		screenPosition.y,
		destinationRectangle.width * m_displayScale * displayRatio,
		destinationRectangle.height * m_displayScale
	};

	// スプライトシートから指定範囲を切り取って描画する
	DrawRegion(&m_atlas, screenDestination, clippedSource);
}

void HudRenderer::DrawRegion(
	Texture* pTexture, const HudRect& destination,
	const HudRect& source, float alpha,
	float rotationAngle)
{
	if (!pTexture ||
		!pTexture->GetResource() ||
		!IsValidRectangle(destination) ||
		!IsValidRectangle(source) ||
		!isfinite(rotationAngle))
	{
		return;
	}

	const float textureWidth = static_cast<float>(pTexture->GetWidth());
	const float textureHeight = static_cast<float>(pTexture->GetHeight());

	// 画像の外側を読み込まない。サイズ0の場合も除外する
	if (textureWidth <= 0.0f || textureHeight <= 0.0f ||
		source.x < 0.0f || source.y < 0.0f ||
		source.width > textureWidth - source.x ||
		source.height > textureHeight - source.y)
	{
		return;
	}
	
	const float centerX = destination.x + destination.width * 0.5f;
	const float centerY = destination.y + destination.height * 0.5f;
	if (!isfinite(centerX) || !isfinite(centerY))
	{
		return;
	}

	// ピクセル座標を0～1のUVへ変換する。Spriteは中心座標で指定する
	Sprite::SetTexture(pTexture);
	
	// 回転時は矩形の中心を原点にしてから回転し、画面上の中心へ移動する
	const bool hasRotation = rotationAngle != 0.0f;
	if (hasRotation)
	{
		const XMMATRIX rotationMatrix =
			XMMatrixRotationZ(rotationAngle);
		const XMMATRIX translationMatrix =
			XMMatrixTranslation(centerX, centerY, 0.0f);
		XMFLOAT4X4 worldMatrix{};
		XMStoreFloat4x4(&worldMatrix,
			XMMatrixTranspose(rotationMatrix * translationMatrix));
		Sprite::SetWorld(worldMatrix);
		Sprite::SetOffset({ 0.0f, 0.0f });
	}
	else
	{
		Sprite::SetOffset({ centerX, centerY });
	}

	Sprite::SetSize({ destination.width, -destination.height });
	Sprite::SetUVPos({ source.x / textureWidth, source.y / textureHeight });
	Sprite::SetUVScale({ source.width / textureWidth, source.height / textureHeight });
	Sprite::SetColor({ 1.0f, 1.0f, 1.0f, ClampUnitRatio(alpha) });
	Sprite::Draw();

	// 後から描くHUDが回転しないように、使用した行列を戻す。
	if (hasRotation)
	{
		XMFLOAT4X4 worldMatrix{};
		XMStoreFloat4x4(&worldMatrix, XMMatrixIdentity());
		Sprite::SetWorld(worldMatrix);
	}
}

void HudRenderer::DrawNumber(
	const string& text, float x, float y,
	float scale, const HudNumberStyle& numberStyle,
	float alpha)
{
	if (text.empty() || !isfinite(scale) || scale <= 0.0f ||
		!isfinite(x) || !isfinite(y) ||
		!isfinite(numberStyle.height) || numberStyle.height <= 0.0f ||
		!isfinite(numberStyle.spacing) ||
		!isfinite(numberStyle.maxWidth) || numberStyle.maxWidth <= 0.0f)
	{
		return;
	}

	const float digitHeight = numberStyle.height * scale;
	const float maximumWidth = numberStyle.maxWidth * scale;
	if (!isfinite(digitHeight) || !isfinite(maximumWidth) ||
		digitHeight <= 0.0f || maximumWidth <= 0.0f)
	{
		return;
	}

	// 描画する数字の幅を先に合計する。文字の縦横比は切り取り範囲から求める
	size_t digitCount = 0;
	float totalDigitWidth = 0.0f;
	float minimumDigitWidth = 0.0f;

	for (const char character : text)
	{
		if (character < '0' || character > '9') continue;
		
		const int digitIndex = character - '0';
		const HudRect& sourceRectangle = numberStyle.digits[digitIndex];

		if (!IsValidRectangle(sourceRectangle)) return;

		const float digitWidth =
			digitHeight * sourceRectangle.width / sourceRectangle.height;

		if (!isfinite(digitWidth) || digitWidth <= 0.0f) return;

		if (digitCount == 0 || digitWidth < minimumDigitWidth)
		{
			minimumDigitWidth = digitWidth;
		}

		++digitCount;
		totalDigitWidth += digitWidth;
	}

	if (digitCount == 0) return;

	// 負の間隔で数字を詰められる。ただし極端な重なりや逆方向への移動を防ぐ
	constexpr float MaximumOverlapRatio = 0.75f;
	const float spacing = (max)(numberStyle.spacing * scale,
		-minimumDigitWidth * MaximumOverlapRatio);
	const float totalWidth =
		totalDigitWidth + spacing * static_cast<float>(digitCount - 1);

	if (!isfinite(totalWidth) || totalWidth <= 0.0f) return;

	// パネルに収まらない場合は、文字の幅・高さ・間隔を同じ倍率で縮小する
	const float fitScale = (min)(1.0f, maximumWidth / totalWidth);
	const float finalDigitHeight = digitHeight * fitScale;
	const float finalSpacing = spacing * fitScale;
	float drawPositionX = x - totalWidth * fitScale * 0.5f;

	for (const char character : text)
	{
		if (character < '0' || character > '9') continue;

		const int digitIndex = character - '0';
		const HudRect& sourceRectangle = numberStyle.digits[digitIndex];
		const float digitWidth =
			finalDigitHeight * sourceRectangle.width / sourceRectangle.height;
		const HudRect destinationRectangle =
		{
			drawPositionX, y, digitWidth, finalDigitHeight 
		};
		DrawRegion(&m_atlas, destinationRectangle, sourceRectangle, alpha);
		drawPositionX += digitWidth + finalSpacing;
	}
}

void HudRenderer::DrawDamageNumbers(const vector<HudDamageNumber>& numbers)
{
	const float screenWidth = static_cast<float>(GetRenderWidth());
	const float screenHeight = static_cast<float>(GetRenderHeight());

	if (!m_ready ||
		screenWidth <= 0.0f ||
		screenHeight <= 0.0f ||
		numbers.empty())
	{
		return;
	}

	ScopedSpritePass spritePass(screenWidth, screenHeight);
	
	if (!spritePass.IsValid()) return;

	const float displayScale = (min)(screenWidth / HudLayout::Width,
		screenHeight / HudLayout::Height);

	for (const HudDamageNumber& damageNumber : numbers)
	{
		if (damageNumber.damage <= 0 ||
			!isfinite(damageNumber.position.x) ||
			!isfinite(damageNumber.position.y))
		{
			continue;
		}

		const string damageText = to_string(damageNumber.damage);

		// 赤色の数字を使用し、数字列全体を敵の頭上で中央揃えにする
		DrawNumber(
			damageText, damageNumber.position.x, damageNumber.position.y,
			displayScale, HudLayout::DamageNumbers,
			damageNumber.alpha);
	}
}

void HudRenderer::DrawAim(const HudAimScreen& aim, float displayScale)
{
	if (!isfinite(displayScale) || displayScale <= 0.0f) return;

	// 始点座標はすでに画面のピクセル座標。画像のサイズだけ拡大・縮小する
	if (aim.showMarker)
	{
		const float markerSize = HudLayout::MarkerSize * displayScale;

		const HudRect markerDestination =
		{
			aim.marker.x - markerSize * 0.5f,
			aim.marker.y - markerSize * 0.5f,
			markerSize, markerSize
		};

		DrawRegion(&m_atlas, markerDestination, HudLayout::Marker);
	}

	if (!aim.showArrow) return;

	// 矢印の始点から終点へ向かうベクトルを求める

	const float directionX = aim.end.x - aim.start.x;
	const float directionY = aim.end.y - aim.start.y;
	const float arrowLength = hypot(directionX, directionY);
	if (!isfinite(arrowLength) ||
		arrowLength < HudLayout::MinArrowPixels)
	{
		return;
	}

	const float arrowHeight = HudLayout::ArrowHeight * displayScale;
	const float centerX = aim.start.x + directionX * 0.5f;
	const float centerY = aim.start.y + directionY * 0.5f;
	const HudRect arrowDestination =
	{
		centerX - arrowLength * 0.5f,
		centerY - arrowHeight * 0.5f,
		arrowLength, arrowHeight
	};

	// 元画像は左向きなので、右向きを基準とした角度から180度引く
	// 画面上ではY軸が下方向のため、この角度で発射方向を向く
	const float rotationAngle = atan2(directionY, directionX) - XM_PI;
	DrawRegion(
		&m_atlas, arrowDestination,
		HudLayout::Arrow, 1.0f,
		rotationAngle);
}
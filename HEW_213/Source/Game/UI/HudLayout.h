#pragma once

//========================================
// UIを配置する際の基準位置
// ウィンドウサイズが変更された場合も、
// 指定された基準位置に合わせて座標を補正する
//========================================
enum class HudAnchor
{
    TopLeft,       // 左上
    TopCenter,     // 上中央
    TopRight,      // 右上

    MiddleLeft,    // 左中央
    Center,        // 画面中央
    MiddleRight,   // 右中央

    BottomLeft,    // 左下
    BottomCenter,  // 下中央
    BottomRight    // 右下
};

//========================================
// 画像内の切り取り範囲と、
// 基準画面での表示範囲をピクセル単位で指定する
//========================================
struct HudRect
{
    float x;      // 左上のX座標
    float y;      // 左上のY座標
    float width;
    float height;
};
struct HudPart
{
    HudRect source;       // スプライトシート内の切り取り範囲
    HudRect destination;  // 基準画面上の表示範囲
    HudAnchor anchor;     // UIを配置する際の基準位置
};
//========================================
// 数字ごとの切り取り範囲と描画時の高さ・間隔をまとめた設定
//========================================
struct HudNumberStyle
{
    HudRect digits[10]; // 0～9の順番。文字ごとに幅を指定する
    float height;       // 基準画面上の文字の高さ
    float spacing;      // 数字同士の間隔。負の値なら間隔を詰める
    float maxWidth;     // 数字列全体の最大表示幅
};

namespace HudLayout
{
    constexpr float Width  = 1280.0f;
    constexpr float Height = 720.0f;
    constexpr char Atlas[] = "Assets/UI/stage01_hud_atlas.png";

    //========================================
    // source      = {  画像内の左上X, Y, 幅, 高さ}
    // destination = {基準画面の左上X, Y, 幅, 高さ}
    // anchor      = UIを配置する際の基準位置
    //========================================

    //========================================
    // ボスHPバー
    //========================================

    // ボスHPバーの背景
    constexpr HudPart BossFrame =
    {
        { 8, 331, 399, 51 },
        { 440, 24, 399, 51 },
        HudAnchor::TopCenter
    };

    // ボスHPバーのゲージ
    constexpr HudPart BossFill =
    {
        { 16, 387, 383, 41 },
        { 448, 29, 383, 41 },
        HudAnchor::TopCenter
    };

    // ボスアイコン
    constexpr HudPart BossIcon =
    {
        { 415, 327, 103, 104 },
        { 364, 8, 83, 84 },
        HudAnchor::TopCenter
    };

    //========================================
    // ゲームプレイ中のUI
    //========================================

    // 敵追加UI
    constexpr HudPart NextWave =
    {
        { 0, 252, 488, 74 },
        { 900, 22, 360, 57 },
        HudAnchor::TopRight
    };

    // 残り手数UI
    constexpr HudPart Shots =
    {
        { 0, 146, 240, 103 },
        { 1032, 588, 224, 96 },
        HudAnchor::BottomRight
    };

    // リセットUI
    constexpr HudPart Retry =
    {
        { 240, 150, 248, 99 },
        { 24, 628, 220, 88 },
        HudAnchor::BottomLeft
    };

    //========================================
    // 勝利・敗北画面用UI
    //========================================

    // WIN画像
    constexpr HudPart Clear =
    {
        { 8, 440, 123, 62 },
        { 517, 250, 246, 124 },
        HudAnchor::Center
    };

    // LOSE画像
    constexpr HudPart GameOver =
    {
        { 136, 437, 136, 66 },
        { 504, 246, 272, 132 },
        HudAnchor::Center
    };

    // 左クリックしてもう一度遊ぶ
    constexpr HudPart ReplayMessage =
    {
        { 469, 49, 482, 41 },
        { 351, 408, 578, 49 },
        HudAnchor::Center
    };

    //========================================
    // タイトル画面用UI
    //========================================

    // タイトルロゴ
    constexpr HudPart TitleLogo =
    {
        { 490, 93, 505, 233 },
        { 236, 112, 808, 373 },
        HudAnchor::Center
    };

    // 左クリックしてゲームを始める
    constexpr HudPart StartMessage =
    {
        { 469, 4, 508, 41 },
        { 335, 562, 610, 49 },
        HudAnchor::BottomCenter
    };

    // 始点マーカー
    constexpr HudRect Marker = { 288,453,37,36 };
    // 進行方向を示す矢印
    constexpr HudRect Arrow  = { 332,435,114,71 };
    constexpr float MarkerSize     = 40.0f;
    constexpr float ArrowHeight    = 32.0f;
    constexpr float MinArrowPixels = 1.0f;

    //========================================
    // 黄色の数字：通常HUD用。数字間隔は負の値にすると狭くなる
    //========================================
    constexpr HudNumberStyle NormalNumbers = 
    {
        {   
            // 0, 1, 2,
            // 3, 4, 5,
            // 6, 7, 8,
            // 9
            {3,0,42,71}, {48,0,33,71}, {89,0,41,71},
            {136,0,43,71}, {184,0,44,71}, {234,0,44,71},
            {283,0,43,71}, {332,0,36,71}, {373,0,43,71},
            {422,0,43,71}
        },
        38.0f, // 数字の高さ
        -2.0f, // 数字同士の間隔
        46.0f  // 数字列の最大幅（パネルの空白に合わせる）
    };

    //========================================
    // 赤い数字：敵の頭上のダメージ表示用。
    //========================================
    constexpr HudNumberStyle DamageNumbers = 
    {
        {
            // 0, 1, 2,
            // 3, 4, 5,
            // 6, 7, 8,
            // 9
            {4,72,43,69}, {49,72,34,69}, {90,72,42,69},
            {137,72,43,69}, {186,72,43,69}, {236,72,43,69},
            {284,72,43,69}, {333,72,37,69}, {373,72,43,69},
            {422,72,43,69}
        },
        44.0f, // 数字の高さ
        -3.0f, // 数字同士の間隔
        184.0f // 数字列の最大幅
    };

    //========================================
    // パネルの左上からの相対位置。Xは数字列の中央、Yは数字の上端。
    //========================================
    constexpr float NextNumberOffsetX = 38.0f;
    constexpr float NextNumberOffsetY = 10.0f;
    constexpr float ShotsNumberOffsetX = 130.0f;
    constexpr float ShotsNumberOffsetY = 25.0f;
}

//========================================
// 共通IDマスクからシルエット輪郭を抽出する。
// 
// t0 : モデルIDマスク
// t1 : シーン全体の深度
// 
// モデルIDを使って個別の色と横幅を取得する。
//========================================

#define MAX_OUTLINE_OBJECTS 128

Texture2D<float> objectIds : register(t0);
Texture2D<float> sceneDepth : register(t1);

cbuffer BatchPalette : register(b0)
{
	// モデルごとの輪郭色
	float4 outlineColors[MAX_OUTLINE_OBJECTS];
	
	// モデルごとの線幅
	float4 outlineWidths[MAX_OUTLINE_OBJECTS];
	
	// 画面サイズ
	float2 renderSize;
	
	// 深度比較の許容誤差
	float depthTolerance;

    // 今回のバッチに含まれるモデル数
	uint objectCount;
};

struct PSInput
{
	float4 position              : SV_POSITION;
	nointerpolation float radius : TEXCOORD0;
};

// R8_UNORMの値を整数のモデルIDに戻す
uint ReadObjectId(int2 pixel)
{
	return (uint) round(
        objectIds.Load(int3(pixel, 0)) * 255.0f
    );
}

float4 main(PSInput input) : SV_TARGET
{
    // 現在処理している画面のピクセル座標
	int2 pixel = int2(input.position.xy);
	int2 screenSize = int2(renderSize);

    // 画面の外なら描画しない
	if (pixel.x < 0 ||
        pixel.y < 0 ||
        pixel.x >= screenSize.x ||
        pixel.y >= screenSize.y)
	{
		discard;
	}

    // モデル本体の内側には輪郭を描かない
	if (ReadObjectId(pixel) != 0u)
	{
		discard;
	}

    // 現在のピクセルにあるシーンの深度
	float currentDepth = sceneDepth.Load(int3(pixel, 0));

    // この矩形の輪郭探索半径
	int radius = clamp((int) input.radius, 1, 8);

    //========================================
    // 周辺のピクセルを探索
    //========================================

    [loop]
	for (int dy = -radius; dy <= radius; ++dy)
	{
        [loop]
		for (int dx = -radius; dx <= radius; ++dx)
		{
			int distanceSquared = dx * dx + dy * dy;

            // 円形の探索範囲だけ使用
			if (distanceSquared > radius * radius) continue;

            // 調査するピクセル
			int2 neighbor = pixel + int2(dx, dy);

            // 画面の外は除外
			if (neighbor.x < 0 ||
                neighbor.y < 0 ||
                neighbor.x >= screenSize.x ||
                neighbor.y >= screenSize.y)
			{
				continue;
			}

            // 周辺ピクセルのモデルID
			uint id = ReadObjectId(neighbor);

			if (id == 0u || id > objectCount) continue;

            // そのモデル自身の線幅を取得
			int objectRadius = clamp((int) outlineWidths[id - 1].x, 1, 8);

            // モデルの線幅を超えていれば除外
			if (distanceSquared >
                objectRadius * objectRadius)
			{
				continue;
			}

            // 周辺のモデル表面の深度
			float sourceDepth =
                sceneDepth.Load(int3(neighbor, 0));

            // 手前の物体を輪郭で隠さない
			if (sourceDepth <=
                currentDepth + depthTolerance)
			{
                // IDに対応する輪郭色を出力
				return outlineColors[id - 1];
			}
		}
	}

    // 輪郭ではないピクセルは描画しない
	discard;

	return float4(0, 0, 0, 0);
}
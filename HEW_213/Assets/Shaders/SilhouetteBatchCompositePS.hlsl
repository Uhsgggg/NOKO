//========================================
// 共通IDマスクからシルエット輪郭を抽出する。
// 
// t0 : モデルIDマスク
// t1 : シーン全体の深度
// 
// モデルIDを使って個別の色と横幅を取得する。
//========================================

#define MAX_OUTLINE_OBJECTS 128

// モデルIDマスク
Texture2D<float> objectIds : register(t0);
// シーン全体の深度
Texture2D<float> sceneDepth : register(t1);

// モデルごとの輪郭設定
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

// IDマスクからモデル番号を取得する
uint ReadObjectId(int2 pixel)
{
	return (uint) round(
        objectIds.Load(int3(pixel, 0)) * 255.0f
    );
}

float4 main(PSInput input) : SV_TARGET
{
	//========================================
	// 現在のピクセル情報
	//========================================
	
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

	// 現在のモデルIDを取得する
	// 0なら背景、それ以外はモデル
	uint currentId = ReadObjectId(pixel);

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

            // 円形の探索範囲だけ調べる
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
			uint neighborId = ReadObjectId(neighbor);

			// 無効なIDは除外
			if (neighborId == 0u ||
				neighborId > objectCount)
			{
				continue;
			}

			// 同じモデル同士は境界ではない
			if (neighborId == currentId) continue;
			
            // そのモデル自身の線幅を取得
			int objectRadius = clamp(
				(int) outlineWidths[neighborId - 1].x, 1, 8);

            // モデルの線幅を超えていれば除外
			if (distanceSquared >
                objectRadius * objectRadius)
			{
				continue;
			}

            // 周囲のモデルの深度
			float neighborDepth =
                sceneDepth.Load(int3(neighbor, 0));

            //====================================
            // 背景とモデルの境界
            //====================================

			if (currentId == 0u)
			{
                // 輪郭の元となるモデルが
                // 描画先の物体より手前なら描く
				if (neighborDepth <=
                    currentDepth + depthTolerance)
				{
					return outlineColors[
                        neighborId - 1
                    ];
				}
			}

            //====================================
            // モデル同士が重なった境界
            //====================================
			else
			{
                // 異なるモデル同士の境界専用の許容誤差
				const float overlapDepthEpsilon = 0.0000001f;

				// 周囲のモデルが手前にあれば、
				// そのモデルの輪郭色を描画する
				if (neighborDepth + overlapDepthEpsilon < currentDepth)
				{
					return outlineColors[neighborId - 1];
				}
			}
		}
	}

    // 輪郭に該当しない部分は描画しない
	discard;

	return float4(0, 0, 0, 0);
}
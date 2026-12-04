//========================================
// シルエットアウトライン合成用ピクセルシェーダー
//========================================
// t0 : 現在のモデルのシルエットマスク
//      各ピクセルに深度値が保存されている。
//      -1.0はモデルが存在しない場所を表す。
// 
// t1 : シーン全体の深度テクスチャ
//      手前にある別のモデルを、輪郭線で
//      上書きしないために使用する。
Texture2D<float> objectMaskDepth : register(t0);
Texture2D<float> sceneDepth : register(t1);

// C++から受け取るアウトライン設定
cbuffer OutlineSettings : register(b0)
{
	// 描画する輪郭線のRGBA色
	float4 outlineColor;
    
	// x : 輪郭線の半径（ピクセル単位）
	// y : 描画先の横幅
	// z : 描画先の縦幅
	// w : 深度比較時の許容誤差
	float4 outlineInfo;
};

float4 main(float4 position : SV_POSITION) : SV_TARGET
{
	// 現在処理している画面上のピクセル座標
	int2 pixel = int2(position.xy);

    //========================================
	// モデル本体の内側は描画しない
    //========================================

	// マスクに深度値が存在する場合は、
	// このモデル本体のピクセルなので除外する。
	if (objectMaskDepth.Load(int3(pixel, 0)) >= 0.0f)
	{
		discard;
	}

	//========================================
	// アウトラインの設定を取得
    //========================================
	
	// 現在の画面位置にあるシーン全体の深度
	float destinationDepth = sceneDepth.Load(int3(pixel, 0));
	
	// 輪郭線の太さ
	int radius = (int) outlineInfo.x;
	// 描画先の画面サイズ
	int2 size = int2(outlineInfo.yz);
	// 深度比較時の許容誤差
	float threshold = outlineInfo.w;

	//========================================
	// 周囲のピクセルを調べる
    //========================================

    [loop]
	for (int dy = -radius; dy <= radius; ++dy)
	{
        [loop]
		for (int dx = -radius; dx <= radius; ++dx)
		{
			// 正方形ではなく円形の範囲に制限
			if (dx * dx + dy * dy > radius * radius)
			{
				continue;
			}

			// 調査する範囲のピクセル座標
			int2 neighbor = pixel + int2(dx, dy);

			// 画面の外側なら調べない
			if (neighbor.x < 0 || neighbor.y < 0 ||
                neighbor.x >= size.x || neighbor.y >= size.y)
			{
				continue;
			}

			// 周囲のピクセルのモデル深度を取得
			float sourceDepth = objectMaskDepth.Load(int3(neighbor, 0));
			// 次のピクセルを調べる
			if (sourceDepth < 0.0f) continue;

            //========================================
			// 手前の物体を輪郭線で隠さない
			//========================================
			
			// 輪郭の元となるモデル表面が、
			// 描画先にある物体より手前なら描画する。
			if (sourceDepth <= destinationDepth + threshold)
			{
				return outlineColor;
			}
		}
	}

	//========================================
	// 輪郭線ではない場所は描画しない
	//========================================
	
	discard;
	
	return float4(0, 0, 0, 0);
}

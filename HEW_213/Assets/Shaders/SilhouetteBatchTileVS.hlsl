//========================================
// 枠線合成用の矩形を生成する頂点シェーダー
// 
// 頂点バッファは使わず、SV_VertexIDから
// 矩形1枚分の6頂点を生成する。
// 
// SV_InstanceIDによって各矩形を区別する。
//========================================

struct TileRecord
{
	// Left, Top, Right, Bottomのピクセル座標
	float4 rect;
	
	// xに輪郭探索の最大半径を格納
	float4 info;
};

// C++から渡される矩形の配列
StructuredBuffer<TileRecord> tileRecords : register(t2);

// 画面サイズの逆数
cbuffer ScreenInfo : register(b0)
{
	float2 inverseSize;
	float2 padding;
};

struct VSOutput
{
	float4 position : SV_POSITION;
	
	// 矩形内では補間せず一定の半径を使う
	nointerpolation float radius : TEXCOORD0;
};

VSOutput main(
	uint vertexID : SV_VertexID, 
	uint instanceID : SV_InstanceID)
{
	// 2つの三角形を使って四角形を作る
	float2 uv;
	
	if (vertexID == 0)      uv = float2(0, 0);
	else if (vertexID == 1) uv = float2(1, 0);
	else if (vertexID == 2) uv = float2(0, 1);
	else if (vertexID == 3) uv = float2(0, 1);
	else if (vertexID == 4) uv = float2(1, 0);
	else                    uv = float2(1, 1);
	
	// インスタンス番号に対応する矩形を取得
	TileRecord tile = tileRecords[instanceID];
	
	// 矩形内の頂点位置を計算
	float2 posPx = lerp(tile.rect.xy, tile.rect.zw, uv);
	
	VSOutput output;
	
	// ピクセル座標をクリップ空間へ変換
	output.position = float4(
		posPx.x * inverseSize.x * 2.0f - 1.0f,
		1.0f - posPx.y * inverseSize.y * 2.0f,
		0.0f,
		1.0f
	);
	
	output.radius = tile.info.x;
	
	return output;
}
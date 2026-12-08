//========================================
// 共通シルエットマスク用ピクセルシェーダー
// 
// 背景にはID=0、各モデルにはID=1～128を付ける。
// 
// R8_UNORM形式は0～1の値を保存する形式なので、
// モデルIDを255で割って出力する。
//========================================

cbuffer MaskObject : register(b0)
{
	float4 objectInfo;
}

float4 main(float4 position : SV_POSITION) : SV_TARGET
{
	// C++が送ったモデルIDを出力する
	return objectInfo.x;
}
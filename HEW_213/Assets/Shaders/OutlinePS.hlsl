cbuffer OutlineColorBuffer : register(b0)
{
	float4 outlineColor;
};

// アウトラインのピクセルシェーダー
float4 main() : SV_TARGET
{
	return outlineColor;
}
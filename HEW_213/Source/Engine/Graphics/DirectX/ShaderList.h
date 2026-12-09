#ifndef __SHADER_LIST_H__
#define __SHADER_LIST_H__

#include "Engine/Graphics/DirectX/Shader.h"
#include "Engine/Graphics/Model.h"


class ShaderList
{
	// 定義
public:
	enum VSKind
	{
		VS_WORLD, // SetWVP
		VS_ANIME, // SetWVP,SetBones
		VS_OUTLINE,
		VS_KIND_MAX
	};
	enum PSKind
	{
		PS_LAMBERT, //SetMaterial, SetLight
		PS_SPECULAR, //SetMaterial, SetLight, SetCameraPos
		PS_TOON, // SetMaterial, SetLight
		PS_FOG, // SetMaterial, SetLight,SetFog
		PS_OUTLINE,
		PS_TOON_NORMAL, // Normal-map materials only
		PS_KIND_MAX
	};


public:
	ShaderList();
	~ShaderList();

	static void Init();
	static void Uninit();

	// シェーダー設定
	static VertexShader* GetVS(VSKind vs);
	static PixelShader* GetPS(PSKind ps);

	// 定数バッファへの設定
	static void SetWVP(DirectX::XMFLOAT4X4* wvp);
	static void SetBones(DirectX::XMFLOAT4X4* bones200);
	// マテリアル情報を設定する
	static void SetMaterial(const Model::Material& material);
	// 全FBXモデルで共通使用するシェーダーを設定する
	static void SetGlobalModelShader(PSKind shader);
	// 現在設定されているシェーダーを取得する
	static PSKind GetGlobalModelShader();
	// ノーマルマップの有無を考慮してシェーダーを選択する
	static PSKind ResolveModelShader(bool hasNormalMap);
	// 全FBXモデルのノーマルマップを有効・無効にする
	static void SetNormalMapEnabled(bool enabled);
	static bool IsNormalMapEnabled();
	// ノーマルマップをGPUに設定する
	static void SetNormalMap(Texture* normalTexture,
		float strength = 1.0f, bool flipGreen = false);
	// 以前の関数名も利用できるように残す
	static void SetToonNormalMap(Texture* normalTexture,
		float strength = 1.0f, bool flipGreen = false);
	// 平行光源の情報を設定する
	static void SetLight(DirectX::XMFLOAT4 color,DirectX::XMFLOAT3 dir);
	// ワールド共通の点光源を設定する
	static void SetWorldPointLight(
		const DirectX::XMFLOAT3& position, bool enabled);
	// 以前の関数名も利用できるように残す
	static void SetToonPointLight(
		const DirectX::XMFLOAT3& position, bool enabled);
	static void SetCameraPos(const DirectX::XMFLOAT3 pos);
	static void SetFog(DirectX::XMFLOAT4 color, float start, float range);
	static void SetOutlineColor(const DirectX::XMFLOAT4& color);
	
private:
	static void MakeWorldVS();
	static void MakeAnimeVS();
	static void MakeOutlineVS();

	static void MakeLambertPS();
	static void MakeSpecularPS();
	static void MakeToonPS();
	static void MakeToonNormalPS();
	static void MakeFogPS();
	static void MakeOutlinePS();

private:
	// 生成済みの頂点シェーダーを管理する
	static VertexShader* m_pVS[VS_KIND_MAX];
	// 生成済みのピクセルシェーダーを管理する
	static PixelShader* m_pPS[PS_KIND_MAX];
	// 全FBXモデルで使用するシェーダーの種類
	static PSKind m_globalModelShader;
	// ノーマルマップを使用するかどうか
	static bool m_normalMapEnabled;
	
};

#endif // __SHADER_LIST_H__
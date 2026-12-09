#include "ShaderList.h"

using namespace DirectX;

namespace
{
	// HLSLのMaterial(b0)に対応するデータ
	struct alignas(16) MaterialBufferData
	{
		XMFLOAT4 diffuse;
		XMFLOAT4 ambient;
		XMFLOAT4 specular;
	};

	// HLSLのLight(b1)に対応するデータ
	struct alignas(16) LightBufferData
	{
		XMFLOAT4 diffuse;
		XMFLOAT4 direction;
	};

	// ToonPS.hlslのNormalMapSettings(b2)と対応するデータ
	struct alignas(16) NormalMapBufferData
	{
		float enabled;
		float strength;
		float flipY;
		float padding;
	};


	// HLSLの定数バッファとサイズが一致しているか確認
	static_assert(sizeof(MaterialBufferData) == 48,
		"MaterialBufferData must be 48 bytes.");
	static_assert(sizeof(LightBufferData) == 32,
		"LightBufferData must be 32 bytes.");
	static_assert(sizeof(NormalMapBufferData) == 16,
		"NormalMapBufferData must be 16 bytes.");
}

VertexShader* ShaderList::m_pVS[VS_KIND_MAX];
PixelShader* ShaderList::m_pPS[PS_KIND_MAX];

ShaderList::ShaderList()
{
}
ShaderList::~ShaderList()
{
}

void ShaderList::Init()
{
	MakeWorldVS();
	MakeAnimeVS();
	MakeOutlineVS();
	MakeLambertPS();
	MakeSpecularPS();
	MakeToonPS();
	MakeToonNormalPS();
	MakeFogPS();
	MakeOutlinePS();

	XMFLOAT4X4 mat[250];
	for (int i = 0; i < 250; ++i)
	{
		XMStoreFloat4x4(&mat[i], XMMatrixIdentity());
	}
	SetWVP(mat);
	SetBones(mat);

	Model::Material material = {
		XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f),
		XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f),
		nullptr
	};
	SetMaterial(material);
	SetLight(XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), XMFLOAT3(-1.0f, -1.0f, -1.0f));
	SetCameraPos(XMFLOAT3(0.0f, 1.0f, -2.0f));
	SetFog(XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), 50.0f, 50.0f);
	SetToonNormalMap(nullptr);
	SetToonPointLight(XMFLOAT3(-25.0f, 50.0f, 0.0f), false);
}

void ShaderList::Uninit()
{
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		if (m_pVS[i])
		{
			delete m_pVS[i];
			m_pVS[i] = nullptr;
		}
	}
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		if (m_pPS[i])
		{
			delete m_pPS[i];
			m_pPS[i] = nullptr;
		}
	}
}

VertexShader* ShaderList::GetVS(VSKind vs)
{
	return m_pVS[vs];
}
PixelShader* ShaderList::GetPS(PSKind ps)
{
	return m_pPS[ps];
}

void ShaderList::SetWVP(XMFLOAT4X4* wvp)
{
	for (int i = 0; i < VS_KIND_MAX; ++i)
	{
		// シェーダーが生成されているか確認
		//  - シェーダーポインタがnullptrの場合に、
		//    どの番号の頂点シェーダーが生成されていないか分かる。
		//    例えば、VS_OUTLINEが2番目のインデックスなら、
		//    VertexShader is nullptr. Index: 2と表示される。
		//  - __debugbreak()は、デバッガー上で停止させるためのもの。
		//  - ここでエラーが出たときは、「コールスタックの表示」から
		//    std::vector::size()より下にある、NOKO側の関数を探す。
		//    Shader::WriteBuffer()、PixelShader::Bind()のどこから
		//    呼び出されたかを確認する。ウォッチウィンドウで、
		//    thisやm_pVS[i] / m_pPS[i]を確認する。
		if (m_pVS[i] == nullptr)
		{
			char message[128];

			sprintf_s(message,
				"VertexShader is nullptr.\nIndex: %d", i);
			MessageBox(NULL, message,
				"Shader Error", MB_OK | MB_ICONERROR);
#ifdef _DEBUG
			__debugbreak();
#endif
			return;
		}

		// 定数バッファへWVPを設定
		m_pVS[i]->WriteBuffer(0, wvp);
	}
}
void ShaderList::SetBones(XMFLOAT4X4* bones200)
{
	m_pVS[VS_ANIME]->WriteBuffer(1, bones200);
}
void ShaderList::SetMaterial(const Model::Material& material)
{
	// GPUへ送るマテリアル情報
	MaterialBufferData buffer = {};

	// 拡散色
	buffer.diffuse = material.diffuse;

	// 環境光
	buffer.ambient = material.ambient;

	// 鏡面反射色・光沢
	buffer.specular = material.specular;

	// 現在はambient.wを
	// テクスチャの有無を表すフラグとして使用
	buffer.ambient.w = material.pTexture ? 1.0f : 0.0f;

	// 全ピクセルシェーダーへ設定
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		if (m_pPS[i] == nullptr)
		{
			char message[128];

			sprintf_s(message,
				"PixelShader is nullptr.\nIndex: %d", i);
			MessageBox(NULL, message,
				"Shader Error", MB_OK | MB_ICONERROR);
#ifdef _DEBUG
			__debugbreak();
#endif
			return;
		}

		m_pPS[i]->SetTexture(0, material.pTexture);
		// Materialはb0
		m_pPS[i]->WriteBuffer(0, &buffer);
	}
}
void ShaderList::SetToonNormalMap(
	Texture* normalTexture,
	float strength,
	bool flipGreen)
{
	PixelShader* toonPS = m_pPS[PS_TOON];

	if (!toonPS) return;

	// GPUリソースが存在する場合だけ有効にする
	const bool isValid =
		normalTexture != nullptr &&
		normalTexture->GetResource() != nullptr;

	NormalMapBufferData data = {};


	data.enabled = isValid ? 1.0f : 0.0f;
	data.strength = strength;
	data.flipY = flipGreen ? -1.0f : 1.0f;

	// b2へ設定
	toonPS->WriteBuffer(2, &data);

	// t2へ設定
	// Shaderクラス側にも登録状態を保持する
	toonPS->SetTexture(
		2,
		isValid ? normalTexture : nullptr
	);
}
void ShaderList::SetLight(XMFLOAT4 color, XMFLOAT3 dir)
{
	// GPUへ送るライト情報
	LightBufferData buffer = {};

	// ライトの色・強さ
	buffer.diffuse = color;

	// ライト方向を正規化
	XMVECTOR direction = XMVectorSet(dir.x, dir.y, dir.z, 0.0f);
	direction = XMVector3Normalize(direction);

	// XMVECTORをXMFLOAT4へ保存
	XMStoreFloat4(&buffer.direction, direction);

	// 全ピクセルシェーダーへ設定
	for (int i = 0; i < PS_KIND_MAX; ++i)
	{
		if (m_pPS[i] == nullptr)
		{
			char message[128];

			sprintf_s(message,
				"PixelShader is nullptr.\nIndex: %d", i);
			MessageBox(NULL, message,
				"Shader Error", MB_OK | MB_ICONERROR);
#ifdef _DEBUG
			__debugbreak();
#endif
			return;
		}

		// Lightはb1
		m_pPS[i]->WriteBuffer(1, &buffer);
	}
}
void ShaderList::SetToonPointLight(const DirectX::XMFLOAT3& position, bool enabled)
{
	// 通常トゥーンとノーマルマップ対応トゥーンの両方へ同じ設定を送る
	// HLSLのToonPointLight(b3)に対応する16バイトのデータ
	DirectX::XMFLOAT4 data(
		position.x,
		position.y,
		position.z,
		enabled ? 1.0f : 0.0f
	);

	PixelShader* toonShaders[] =
	{
		m_pPS[PS_TOON],
		m_pPS[PS_TOON_NORMAL]
	};

	for (PixelShader* shader : toonShaders)
	{
		if (shader)
		{
			shader->WriteBuffer(3, &data);
		}
	}
}
void ShaderList::SetCameraPos(const XMFLOAT3 pos)
{
	XMFLOAT4 param[] = {
		{pos.x, pos.y, pos.z, 0.0f}
	};
	m_pPS[PS_SPECULAR]->WriteBuffer(2, param);
	m_pPS[PS_FOG]->WriteBuffer(2, param);
}
void ShaderList::SetFog(XMFLOAT4 color, float start, float range)
{
	XMFLOAT4 param[] = {
		color,
		{start, range, 0.0f, 0.0f}
	};
	m_pPS[PS_FOG]->WriteBuffer(3, param);
}
void ShaderList::SetOutlineColor(const XMFLOAT4& color)
{
	PixelShader* outlinePS = m_pPS[PS_OUTLINE];
	if (!outlinePS)
	{
		MessageBox(NULL, "OutlinePS has not been initialized.",
			"Shader Error", MB_OK | MB_ICONERROR);
		return;
	}
	// PSの定数バッファb0へRGBAを送る
	XMFLOAT4 buffer = color;
	outlinePS->WriteBuffer(0, &buffer);
}

void ShaderList::MakeWorldVS()
{
	m_pVS[VS_WORLD] = new VertexShader();
	HRESULT hr = m_pVS[VS_WORLD]->Load(
		"Assets/Shaders/Compiled/WorldVS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "WorldVS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeAnimeVS()
{
	m_pVS[VS_ANIME] = new VertexShader();
	HRESULT hr = m_pVS[VS_ANIME]->Load(
		"Assets/Shaders/Compiled/AnimeVS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "AnimeVS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeOutlineVS()
{
	m_pVS[VS_OUTLINE] = new VertexShader();
	HRESULT hr = m_pVS[VS_OUTLINE]->Load(
		"Assets/Shaders/Compiled/OutlineVS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "OutlineVS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeLambertPS()
{
	m_pPS[PS_LAMBERT] = new PixelShader();
	HRESULT hr = m_pPS[PS_LAMBERT]->Load(
		"Assets/Shaders/Compiled/LambertPS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "LambertPS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeSpecularPS()
{
	m_pPS[PS_SPECULAR] = new PixelShader();
	HRESULT hr = m_pPS[PS_SPECULAR]->Load(
		"Assets/Shaders/Compiled/SpecularPS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "SpecularPS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeToonPS()
{
	m_pPS[PS_TOON] = new PixelShader();
	HRESULT hr = m_pPS[PS_TOON]->Load(
		"Assets/Shaders/Compiled/ToonPS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "ToonPS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeToonNormalPS()
{
	// 通常トゥーンとは別にノーマルマップ対応版を読み込む
	m_pPS[PS_TOON_NORMAL] = new PixelShader();
	HRESULT hr = m_pPS[PS_TOON_NORMAL]->Load(
		"Assets/Shaders/Compiled/ToonNormalPS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "ToonNormalPS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}

void ShaderList::MakeFogPS()
{
	m_pPS[PS_FOG] = new PixelShader();
	HRESULT hr = m_pPS[PS_FOG]->Load(
		"Assets/Shaders/Compiled/FogPS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "FogPS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}
void ShaderList::MakeOutlinePS()
{
	m_pPS[PS_OUTLINE] = new PixelShader();
	HRESULT hr = m_pPS[PS_OUTLINE]->Load(
		"Assets/Shaders/Compiled/OutlinePS.cso"
	);

	if (FAILED(hr))
	{
		MessageBox(NULL, "OutlinePS.cso の読み込みに失敗しました。",
			"Shader Error", MB_OK | MB_ICONERROR);
	}
}

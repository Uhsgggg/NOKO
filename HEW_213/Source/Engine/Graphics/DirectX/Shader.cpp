#include "Shader.h"
#include <d3dcompiler.h>
#include <stdio.h>
#include <algorithm>
#include <Windows.h>

#pragma comment(lib, "d3dcompiler.lib")

using namespace std;

//----------
// 基本クラス
Shader::Shader(Kind kind)
	: m_kind(kind)
{
}
Shader::~Shader()
{
	for (auto* pBuffer : m_pBuffers)
	{
		SAFE_RELEASE(pBuffer);
	}

	// Shaderが保持しているテクスチャ参照も解放
	for (auto* pTexture : m_pTextures)
	{
		SAFE_RELEASE(pTexture);
	}
}
HRESULT Shader::Load(const char* pFileName)
{
	HRESULT hr = E_FAIL;

	// ファイルを読み込む
	FILE* fp;
	fopen_s(&fp, pFileName, "rb");
	if (!fp) { return hr; }

	// ファイルのサイズを調べる
	int fileSize = 0;
	fseek(fp, 0, SEEK_END);
	fileSize = ftell(fp);

	// メモリに読み込み
	fseek(fp, 0, SEEK_SET);
	char* pData = new char[fileSize];
	fread(pData, fileSize, 1, fp);
	fclose(fp);

	// シェーダー作成
	hr = Make(pData, fileSize);
	
	// 終了処理
	if (pData) { delete[] pData; }
	return hr;
}
HRESULT Shader::Compile(const char *pCode)
{
	static const char *pTargetList[] = 
	{
		"vs_5_0",
		"ps_5_0"
	};

	HRESULT hr;
	ID3DBlob *pBlob;
	ID3DBlob *error;
	UINT compileFlag = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
	hr = D3DCompile(pCode, strlen(pCode), nullptr, nullptr, nullptr,
		"main", pTargetList[m_kind], compileFlag, 0, &pBlob, &error);
	if (FAILED(hr)) { return hr; }

	// シェーダ作成
	hr = Make(pBlob->GetBufferPointer(), (UINT)pBlob->GetBufferSize());
	SAFE_RELEASE(pBlob);
	SAFE_RELEASE(error);
	return hr;
}

void Shader::WriteBuffer(UINT slot, void* pData)
{
	// 配列範囲外なら終了
	if (slot >= m_pBuffers.size()) return;

	// 使用されていないスロットなら終了
	if (m_pBuffers[slot] == nullptr) return;

	if (pData == nullptr) return;

	// 指定されたb番号のGPUバッファを更新
	GetContext()->UpdateSubresource(
		m_pBuffers[slot],
		0,
		nullptr,
		pData,
		0,
		0
	);
}
void Shader::SetTexture(UINT slot, Texture* tex)
{
	// 指定されたスロットが範囲外なら終了
	if (slot >= m_pTextures.size())
	{
		return;
	}

	// テクスチャがなければnullptrを設定
	ID3D11ShaderResourceView* pNewResource =
		tex ? tex->GetResource() : nullptr;

	// 新しいリソースを保持する
	if (pNewResource)
	{
		pNewResource->AddRef();
	}

	// 前回保持していたリソースを解放
	SAFE_RELEASE(m_pTextures[slot]);

	// 新しいリソースを登録
	m_pTextures[slot] = pNewResource;

	// シェーダーへ反映
	switch (m_kind)
	{
	case Vertex:
		GetContext()->VSSetShaderResources(
			slot, 1, &m_pTextures[slot]
		);
		break;

	case Pixel:
		GetContext()->PSSetShaderResources(
			slot, 1, &m_pTextures[slot]
		);
		break;
	}
}

HRESULT Shader::Make(void* pData, UINT size)
{
	ID3D11Device* pDevice = GetDevice();

	// シェーダーの構造を解析する
	ID3D11ShaderReflection* pReflection = nullptr;

	HRESULT hr = D3DReflect(
		pData,
		size,
		IID_PPV_ARGS(&pReflection)
	);

	if (FAILED(hr)) return hr;


	D3D11_SHADER_DESC shaderDesc = {};

	hr = pReflection->GetDesc(&shaderDesc);

	if (FAILED(hr))
	{
		SAFE_RELEASE(pReflection);
		return hr;
	}

	//========================================
	// 必要なスロット数を調べる
	//========================================

	UINT constantBufferSlots = 0;
	UINT textureSlots = 0;

	for (UINT i = 0; i < shaderDesc.BoundResources; ++i)
	{
		D3D11_SHADER_INPUT_BIND_DESC bindDesc = {};

		if (FAILED(pReflection->GetResourceBindingDesc(
			i, &bindDesc)))
		{
			continue;
		}

#ifdef _DEBUG
		// 定数バッファの場合だけ登録情報を表示する
		if (bindDesc.Type == D3D_SIT_CBUFFER)
		{
			// 出力する文字列を格納する
			char message[256] = {};

			// シェーダーの種類を判定する
			const char* shaderStage =
				m_kind == Vertex ? "VS" : "PS";

			// バッファ名とスロット番号を文字列にする
			sprintf_s(
				message,
				"[Shader Bindings][%s] %s -> b%u\n",
				shaderStage,
				bindDesc.Name,
				bindDesc.BindPoint
			);

			// Visual Studioのデバッグ出力に表示する
			OutputDebugStringA(message);
		}
#endif

		const UINT slotEnd =
			bindDesc.BindPoint + bindDesc.BindCount;

		if (bindDesc.Type == D3D_SIT_CBUFFER)
		{
			constantBufferSlots =
				(max)(constantBufferSlots, slotEnd);
		}
		else if (
			bindDesc.Type == D3D_SIT_TEXTURE ||
			bindDesc.Type == D3D_SIT_STRUCTURED)
		{
			textureSlots =
				(max)(textureSlots, slotEnd);
		}
	}

	// b0～b3が必要なら4要素を確保する
	m_pBuffers.resize(constantBufferSlots, nullptr);

	// t0～t2が必要なら3要素を確保する
	m_pTextures.resize(textureSlots, nullptr);

	//========================================
	// 実際のb番号に対応するバッファを作る
	//========================================

	for (UINT i = 0; i < shaderDesc.BoundResources; ++i)
	{
		D3D11_SHADER_INPUT_BIND_DESC bindDesc = {};

		if (FAILED(pReflection->GetResourceBindingDesc(
			i, &bindDesc)))
		{
			continue;
		}

		if (bindDesc.Type != D3D_SIT_CBUFFER) continue;


		// NOKOでは1つのcbufferにつき
		// 1つのスロットを使用する
		if (bindDesc.BindCount != 1)
		{
			SAFE_RELEASE(pReflection);
			return E_NOTIMPL;
		}

		ID3D11ShaderReflectionConstantBuffer* cbuf =
			pReflection->GetConstantBufferByName(
				bindDesc.Name
			);

		if (!cbuf)
		{
			SAFE_RELEASE(pReflection);
			return E_FAIL;
		}

		D3D11_SHADER_BUFFER_DESC bufferDesc = {};

		hr = cbuf->GetDesc(&bufferDesc);

		if (FAILED(hr))
		{
			SAFE_RELEASE(pReflection);
			return hr;
		}

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = bufferDesc.Size;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

		// ループ番号iではなくBindPointを使用
		const UINT slot = bindDesc.BindPoint;

		hr = pDevice->CreateBuffer(
			&desc,
			nullptr,
			&m_pBuffers[slot]
		);

		if (FAILED(hr))
		{
			SAFE_RELEASE(pReflection);
			return hr;
		}
	}

	//========================================
	// 解析終了
	//========================================

	SAFE_RELEASE(pReflection);

	// 頂点シェーダー / ピクセルシェーダーを作成
	return MakeShader(pData, size);
}

//----------
// 頂点シェーダ
VertexShader::VertexShader()
	: Shader(Shader::Vertex)
	, m_pVS(nullptr)
	, m_pInputLayout(nullptr)
{
}

VertexShader::~VertexShader()
{
	SAFE_RELEASE(m_pInputLayout);
	SAFE_RELEASE(m_pVS);
}

void VertexShader::Bind(void)
{
	ID3D11DeviceContext* pContext =	GetContext();
	pContext->VSSetShader(m_pVS, NULL, 0);
	pContext->IASetInputLayout(m_pInputLayout);
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->VSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->VSSetShaderResources(i, 1, &m_pTextures[i]);
}

HRESULT VertexShader::MakeShader(void* pData, UINT size)
{
	HRESULT hr;
	ID3D11Device* pDevice = GetDevice();
	
	// シェーダー作成
	hr = pDevice->CreateVertexShader(pData, size, NULL, &m_pVS);
	if(FAILED(hr)) { return hr; }

	/*
	シェーダ作成時にシェーダリフレクションを通してインプットレイアウトを取得
	セマンティクスの配置などから識別子を作成
	識別子が登録済→再利用、なければ新規作成
	https://blog.techlab-xe.net/dxc-shader-reflection/
	*/

	ID3D11ShaderReflection *pReflection;
	D3D11_SHADER_DESC shaderDesc;
	D3D11_INPUT_ELEMENT_DESC* pInputDesc;
	D3D11_SIGNATURE_PARAMETER_DESC sigDesc;

	DXGI_FORMAT formats[][4] =
	{
		{
			DXGI_FORMAT_R32_UINT,
			DXGI_FORMAT_R32G32_UINT,
			DXGI_FORMAT_R32G32B32_UINT,
			DXGI_FORMAT_R32G32B32A32_UINT,
		}, {
			DXGI_FORMAT_R32_SINT,
			DXGI_FORMAT_R32G32_SINT,
			DXGI_FORMAT_R32G32B32_SINT,
			DXGI_FORMAT_R32G32B32A32_SINT,
		}, {
			DXGI_FORMAT_R32_FLOAT,
			DXGI_FORMAT_R32G32_FLOAT,
			DXGI_FORMAT_R32G32B32_FLOAT,
			DXGI_FORMAT_R32G32B32A32_FLOAT,
		},
	};

	hr = D3DReflect(pData, size, IID_PPV_ARGS(&pReflection));
	if (FAILED(hr)) { return hr; }

	pReflection->GetDesc(&shaderDesc);
	pInputDesc = new D3D11_INPUT_ELEMENT_DESC[shaderDesc.InputParameters];
	for(UINT i = 0; i < shaderDesc.InputParameters; ++ i)
	{
		pReflection->GetInputParameterDesc(i, &sigDesc);
		pInputDesc[i].SemanticName = sigDesc.SemanticName;
		pInputDesc[i].SemanticIndex = sigDesc.SemanticIndex;

		// http://marupeke296.com/TIPS_No17_Bit.html
		BYTE elementCount = sigDesc.Mask;
		elementCount = (elementCount & 0x05) + ((elementCount >> 1) & 0x05);
		elementCount = (elementCount & 0x03) + ((elementCount >> 2) & 0x03);

		switch (sigDesc.ComponentType)
		{
			case D3D_REGISTER_COMPONENT_UINT32:
				pInputDesc[i].Format = formats[0][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_SINT32:
				pInputDesc[i].Format = formats[1][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_FLOAT32:
				pInputDesc[i].Format = formats[2][elementCount - 1];
				break;
		}
		pInputDesc[i].InputSlot = 0;
		pInputDesc[i].AlignedByteOffset = i == 0 ? 0 : D3D11_APPEND_ALIGNED_ELEMENT;
		pInputDesc[i].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
		pInputDesc[i].InstanceDataStepRate = 0;
	}

	hr = pDevice->CreateInputLayout(
		pInputDesc, shaderDesc.InputParameters,
		pData, size, &m_pInputLayout
	);
	
	delete[] pInputDesc;
	return hr;
}

//----------
// ピクセルシェーダ
PixelShader::PixelShader()
	: Shader(Shader::Pixel)
	, m_pPS(nullptr)
{
}
PixelShader::~PixelShader()
{
	SAFE_RELEASE(m_pPS);
}
void PixelShader::Bind(void)
{
	ID3D11DeviceContext* pContext = GetContext();
	pContext->PSSetShader(m_pPS, nullptr, 0);
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->PSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->PSSetShaderResources(i, 1, &m_pTextures[i]);
}
HRESULT PixelShader::MakeShader(void* pData, UINT size)
{
	return GetDevice()->CreatePixelShader(pData, size, NULL, &m_pPS);
}
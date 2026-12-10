#include "StaticFbxModel.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/DirectX/Texture.h"
#include "Engine/Graphics/NormalMapLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

#include <Windows.h>
#include <utility>
#include <string>

using namespace DirectX;
using namespace std;

namespace
{
	// FBXから読み込んだ頂点情報を保存するための構造体
	struct FbxVertex
	{// メモ:１頂点 = 48 byte
		XMFLOAT3 pos;		// 頂点座標
		XMFLOAT3 normal;	// 頂点法線
		XMFLOAT2 uv;		// テクスチャ座標
		XMFLOAT4 color;		// 頂点カラー
	};

	void ShowFbxError(const string& message)
	{
		MessageBox(NULL, message.c_str(),
			"FBX Load Error", MB_OK | MB_ICONERROR);
	}
}

bool StaticFbxModel::Load(const char* pFilePath)
{
	m_meshes.clear();
	m_materialTextures.clear();
	m_materialNormalMaps.clear();
	m_materialDiffuseColors.clear();
	m_materialAmbientColors.clear();
	m_materialSpecularColors.clear();
	m_meshMaterialIndices.clear();

	// モデル読み込みのたびに外接AABBを初期化
	m_boundsMin = XMFLOAT3(FLT_MAX, FLT_MAX, FLT_MAX);
	m_boundsMax = XMFLOAT3(-FLT_MAX, -FLT_MAX, -FLT_MAX);

	Assimp::Importer importer;

	const unsigned int flags =
		aiProcess_Triangulate |
		aiProcess_JoinIdenticalVertices |
		aiProcess_GenNormals |
		aiProcess_PreTransformVertices |
		aiProcess_ConvertToLeftHanded;

	// パスが指定されていない場合
	if (!pFilePath || pFilePath[0] == '\0')
	{
		ShowFbxError("FBX file path is empty.");
		return false;
	}

	// FBXの読み込み
	const aiScene* pScene = importer.ReadFile(pFilePath, flags);

	// 読み込み失敗
	if (!pScene)
	{
		string message = "FBX Load Failed.\n\n";

		message += pFilePath;
		message += "\n\n";
		message += importer.GetErrorString();

		ShowFbxError(message);
		return false;
	}

	// メッシュがない場合
	if (!pScene->HasMeshes())
	{
		ShowFbxError("FBX contains no meshes.");
		return false;
	}
	

	//========================================
	// マテリアルから画像を取得する
	//========================================
	m_materialTextures.resize(pScene->mNumMaterials);
	m_materialNormalMaps.resize(pScene->mNumMaterials);

	for (unsigned int i = 0; i < pScene->mNumMaterials; ++i)
	{
		const aiMaterial* pMaterial =
			pScene->mMaterials[i];

		//========================================
		// ノーマルマップを読み込む
		//========================================

		m_materialNormalMaps[i] =
			NormalMapLoader::Load(
				pScene,
				pMaterial,
				pFilePath
			);

		aiString texturePath;

		// 拡散色テクスチャの参照を取得
		aiReturn result = pMaterial->GetTexture(
			aiTextureType_DIFFUSE,
			0,
			&texturePath
		);

		// PBRマテリアルの場合も確認
		if (result != AI_SUCCESS)
		{
			result = pMaterial->GetTexture(
				aiTextureType_BASE_COLOR,
				0,
				&texturePath
			);
		}

		if (result != AI_SUCCESS) continue;

		unique_ptr<Texture> pTexture(new Texture());

		// FBX内に埋め込まれた画像を探す
		const aiTexture* pEmbedded =
			pScene->GetEmbeddedTexture(texturePath.C_Str());

		HRESULT hr = E_FAIL;

		if (pEmbedded != nullptr)
		{
			// JPEG/PNGなどの圧縮形式を読み込む
			if (pEmbedded->mHeight == 0)
			{
				hr = pTexture->CreateFromMemory(
					pEmbedded->pcData,
					pEmbedded->mWidth
				);
			}
		}
		else
		{
			string fileName = texturePath.C_Str();

			// FBXファイルが保存されているフォルダー
			string fbxPath = pFilePath;

			size_t folderPos = fbxPath.find_last_of("/\\");

			string folder =
				folderPos == string::npos
				? ""
				: fbxPath.substr(0, folderPos + 1);

			// まずFBXと同じフォルダーから探す
			string path = folder + fileName;

			hr = pTexture->Create(path.c_str());

			if (FAILED(hr))
			{
				path = "Assets/Model/" + fileName;

				hr = pTexture->Create(path.c_str());
			}

			if (FAILED(hr))
			{
				// FBXに保存されたフルパスから
				// ファイル名だけを取得する
				const size_t slash =
					fileName.find_last_of("/\\");

				const std::string shortName =
					(slash == std::string::npos)
					? fileName
					: fileName.substr(slash + 1);

				// FBXと同じフォルダーを探す
				std::string candidate =
					folder + shortName;

				hr = pTexture->Create(candidate.c_str());

				// 共通モデルフォルダーも探す
				if (FAILED(hr))
				{
					candidate =
						"Assets/Model/" + shortName;

					hr = pTexture->Create(candidate.c_str());
				}
			}
		}

		// 読み込みが成功し、
		// GPUのShaderResourceViewが存在するときだけ保存
		if (SUCCEEDED(hr) && pTexture->GetResource())
		{
			m_materialTextures[i] = move(pTexture);
		}
		else
		{
			// 読み込みに失敗した画像は使用しない
			m_materialTextures[i].reset();

			std::string message =
				"Color texture load failed:\n";

			message += texturePath.C_Str();

			MessageBoxA(
				nullptr,
				message.c_str(),
				"FBX Texture Error",
				MB_OK | MB_ICONWARNING
			);
		}
	}

	//========================================
	// マテリアル情報を読み込む
	//========================================
	// 拡散色
	m_materialDiffuseColors.resize(
		pScene->mNumMaterials,
		XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f)
	);

	// 環境光成分
	m_materialAmbientColors.resize(
		pScene->mNumMaterials,
		XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f)
	);

	// 鏡面反射色・光沢
	m_materialSpecularColors.resize(
		pScene->mNumMaterials,
		XMFLOAT4(0.0f, 0.0f, 0.0f, 16.0f)
	);

	for (unsigned int i = 0; i < pScene->mNumMaterials; ++i)
	{
		const aiMaterial* pMaterial = pScene->mMaterials[i];

		aiColor3D color;

		// 拡散色
		if (pMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
		{
			m_materialDiffuseColors[i] = XMFLOAT4(
				color.r, color.g, color.b, 1.0f
			);
		}

		// 環境光成分
		if (pMaterial->Get(AI_MATKEY_COLOR_AMBIENT, color) == AI_SUCCESS)
		{
			m_materialAmbientColors[i] = XMFLOAT4(
				color.r, color.g, color.b, 1.0f
			);
		}

		// 鏡面反射色
		if (pMaterial->Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS)
		{
			m_materialSpecularColors[i].x = color.r;
			m_materialSpecularColors[i].y = color.g;
			m_materialSpecularColors[i].z = color.b;
		}

		// 光沢の鋭さ
		float shininess = 16.0f;
		if (pMaterial->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS)
		{
			if (shininess > 0.0f)
			{
				m_materialSpecularColors[i].w = shininess;
			}
		}

		// 鏡面反射の強さ
		float specularStrength = 1.0f;
		if (pMaterial->Get(AI_MATKEY_SHININESS_STRENGTH, specularStrength) == AI_SUCCESS)
		{
			if (specularStrength >= 0.0f)
			{
				m_materialSpecularColors[i].x *= specularStrength;
				m_materialSpecularColors[i].y *= specularStrength;
				m_materialSpecularColors[i].z *= specularStrength;
			}
		}
	}

	//========================================
	// メッシュ変換処理
	//========================================
	for (unsigned int meshIndex = 0; 
		meshIndex < pScene->mNumMeshes; ++meshIndex)
	{
		const aiMesh* pMesh = pScene->mMeshes[meshIndex];

		if (!pMesh || !pMesh->HasPositions()) continue;

		vector<FbxVertex> vertices(pMesh->mNumVertices);

		// メッシュをひとつずつ取り出す処理
		for (unsigned int i = 0; i < pMesh->mNumVertices; ++i)
		{
			// 座標
			const aiVector3D& pos = pMesh->mVertices[i];
			FbxVertex& vertex = vertices[i];

			vertex.pos = XMFLOAT3(pos.x, pos.y, pos.z);

			// 画面上の輪郭処理範囲を絞り込むため、全頂点の範囲を記録
			m_boundsMin.x = (min)(m_boundsMin.x, pos.x);
			m_boundsMin.y = (min)(m_boundsMin.y, pos.y);
			m_boundsMin.z = (min)(m_boundsMin.z, pos.z);
			m_boundsMax.x = (max)(m_boundsMax.x, pos.x);
			m_boundsMax.y = (max)(m_boundsMax.y, pos.y);
			m_boundsMax.z = (max)(m_boundsMax.z, pos.z);
			m_hasLocalBounds = true;

			// 法線
			if (pMesh->HasNormals())
			{
				const aiVector3D& normal = pMesh->mNormals[i];
				vertex.normal = XMFLOAT3(normal.x, normal.y, normal.z);
			}
			else
			{
				vertex.normal = XMFLOAT3(0.0f, 1.0f, 0.0f);
			}

			// UV座標
			if (pMesh->HasTextureCoords(0))
			{
				const aiVector3D& uv = pMesh->mTextureCoords[0][i];
				vertex.uv = XMFLOAT2(uv.x, uv.y);
			}
			else
			{
				vertex.uv = XMFLOAT2(0.0f, 0.0f);
			}

			// 頂点カラー
			vertex.color = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
		}

		// インデックス取得処理を追加
		vector<unsigned int> indices;

		for (unsigned int i = 0; i < pMesh->mNumFaces; ++i)
		{
			const aiFace& face = pMesh->mFaces[i];

			if (face.mNumIndices != 3) continue;

			indices.push_back(face.mIndices[0]);
			indices.push_back(face.mIndices[1]);
			indices.push_back(face.mIndices[2]);
		}
		if (indices.empty()) continue;

		//========================================
		// MeshBufferに頂点を渡す
		//========================================
		// MeshBufferの設定
		MeshBuffer::Description desc = {};

		desc.pVtx = vertices.data(); // 頂点配列の先頭アドレス
		desc.vtxSize = sizeof(FbxVertex);
		desc.vtxCount = static_cast<UINT>(vertices.size());
		desc.isWrite = false; // 作成後に頂点を書き換えるか

		desc.pIdx = indices.data(); // インデックス配列の先頭アドレス
		desc.idxSize = sizeof(unsigned int);
		desc.idxCount = static_cast<UINT>(indices.size());

		desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST; // 描画形式

		// GPUバッファを生成する
		unique_ptr<MeshBuffer> pBuffer(new MeshBuffer());

		HRESULT hr = pBuffer->Create(desc);
		if (FAILED(hr))
		{
			ShowFbxError("MeshBuffer Create Failed\n");
			m_meshes.clear();
			return false;
		}

		m_meshes.push_back(move(pBuffer));
		m_meshMaterialIndices.push_back(pMesh->mMaterialIndex);
	}

	// 1つ以上の描画可能なメッシュを作成できたら trueを返す
	return !m_meshes.empty();
}

//========================================
// 描画関数
//========================================
void StaticFbxModel::Draw(
	const XMFLOAT4X4& world,
	const XMFLOAT4X4& view,
	const XMFLOAT4X4& projection,
	const XMFLOAT4& tint,
	bool drawOutline,
	const XMFLOAT4& outlineColor)
{
	if (m_meshes.empty()) return;

	//========================================
	// World, View, Projection行列
	//========================================
	XMFLOAT4X4 matrices[3] =
	{
		world,
		view,
		projection
	};

	ShaderList::SetWVP(matrices);

	//========================================
	// カメラ位置を取得
	//========================================
	// View行列は転置済みなので元へ戻す
	XMMATRIX viewMatrix = XMMatrixTranspose(XMLoadFloat4x4(&view));

	// View行列の逆行例
	XMMATRIX inverseView = XMMatrixInverse(nullptr, viewMatrix);

	// カメラのワールド座標
	XMFLOAT3 cameraPos;
	XMStoreFloat3(&cameraPos, inverseView.r[3]);

	ShaderList::SetCameraPos(cameraPos);

	//========================================
	// シェーダーを設定
	//========================================

	//========================================
	// 通常のモデル描画
	//========================================
	VertexShader* pVS = ShaderList::GetVS(ShaderList::VS_WORLD);
	if (!pVS) return;

	pVS->Bind();

	//========================================
	// ランプテクスチャの読み込み
	//========================================

	// 全FBXモデルで1つのランプテクスチャを共有する
	static Texture toonRampTexture;
	// 読み込みを試したかどうか
	static bool rampAttempted = false;
	// 読み込みに成功したかどうか
	static bool rampLoaded = false;

	// 現在のシェーダーがトゥーン描画か確認する
	const bool useToonRamp =
		ShaderList::GetGlobalModelShader() == ShaderList::PS_TOON;

	// トゥーン描画の時だけ、最初の1回だけ読み込む
	if (useToonRamp && !rampAttempted)
	{
		rampAttempted = true;
		HRESULT hr = toonRampTexture.Create(
			"Assets/Shaders/ToonRamp.png"
		);

		rampLoaded = SUCCEEDED(hr);

		if (!rampLoaded)
		{
			MessageBox(NULL, "ToonRamp.png の読み込みに失敗しました。",
				"Toom Ramp Error", MB_OK | MB_ICONERROR);
		}
	}

	// トゥーン描画で画像が読み込めなければ描画しない
	if (useToonRamp && !rampLoaded) return;

	//========================================
	// メッシュごとに描画
	//========================================
	for (size_t i = 0; i < m_meshes.size(); ++i)
	{
		Model::Material material = {};

		// マテリアル初期値
		material.diffuse  = XMFLOAT4(1.0f, 1.0f, 1.0f,  1.0f);
		material.ambient  = XMFLOAT4(0.3f, 0.3f, 0.3f,  1.0f);
		material.specular = XMFLOAT4(0.0f, 0.0f, 0.0f, 16.0f);
		material.pTexture = nullptr;

		// メッシュのマテリアル番号
		unsigned int materialIndex = m_meshMaterialIndices[i];

		// Mayaの拡散色
		if (materialIndex < m_materialDiffuseColors.size())
		{
			material.diffuse =
				m_materialDiffuseColors[materialIndex];
		}

		// Mayaの環境光
		if (materialIndex < m_materialAmbientColors.size())
		{
			material.ambient =
				m_materialAmbientColors[materialIndex];
		}

		// Mayaの鏡面反射色・光沢
		if (materialIndex < m_materialSpecularColors.size())
		{
			material.specular =
				m_materialSpecularColors[materialIndex];
		}

		// Mayaの画像テクスチャ
		if (materialIndex < m_materialTextures.size())
		{
			material.pTexture =
				m_materialTextures[materialIndex].get();
		}

		//========================================
		// オブジェクトごとの色を反映
		//========================================
		// 拡散色
		material.diffuse.x *= tint.x;
		material.diffuse.y *= tint.y;
		material.diffuse.z *= tint.z;

		// 環境光
		material.ambient.x *= tint.x;
		material.ambient.y *= tint.y;
		material.ambient.z *= tint.z;

		// Mayaのマテリアル・テクスチャを使って描画
		ShaderList::SetMaterial(material);

		//========================================
		// ノーマルマップを設定する
		//========================================

		// 使用するノーマルマップ
		Texture* normalTexture = nullptr;

		if (materialIndex < m_materialNormalMaps.size())
		{
			normalTexture =
				m_materialNormalMaps[materialIndex].get();
		}

		// ノーマルマップが存在するか確認する
		const bool hasNormal =
			normalTexture && normalTexture->GetResource();

		// 共通設定から使用するシェーダーを取得する
		PixelShader* pPS = ShaderList::GetPS(
			ShaderList::ResolveModelShader(hasNormal)
		);

		if (!pPS) continue;

		// ノーマルマップの情報を共通シェーダーへ送信する
		ShaderList::SetNormalMap(
			normalTexture,
			1.0f,
			false
		);

		// 選択されたシェーダーをGPUに設定する
		pPS->Bind();

		//========================================
		// ランプテクスチャをt1に登録
		//========================================

		// トゥーン描画の場合だけランプテクスチャを設定する
		ID3D11ShaderResourceView* rampResource = 
			useToonRamp ? toonRampTexture.GetResource() : nullptr;
		// ピクセルシェーダーのt1にランプテクスチャを登録する
		GetContext()->PSSetShaderResources(1, 1, &rampResource);

		// メッシュを描画
		m_meshes[i]->Draw();
	}

	// 他の描画処理にt1が残らないよう解除
	ID3D11ShaderResourceView* nullResource = nullptr;
	GetContext()->PSSetShaderResources(1, 1, &nullResource);

	// 次のモデルにノーマルマップ設定が残らないように解除する
	ShaderList::SetNormalMap(nullptr);
}

void StaticFbxModel::DrawSilhouetteMask(
	const DirectX::XMFLOAT4X4& world,
	const DirectX::XMFLOAT4X4& view,
	const DirectX::XMFLOAT4X4& projection)
{
	if (m_meshes.empty()) return;

	// 既存のWVP定数バッファを利用
	XMFLOAT4X4 matrices[3] =
	{
		world,
		view,
		projection
	};

	ShaderList::SetWVP(matrices);

	// 通常のWorldVSをそのまま使用
	VertexShader* pVS = ShaderList::GetVS(ShaderList::VS_WORLD);
	
	if (!pVS) return;

	pVS->Bind();

	// 全メッシュを同じマスクへ描く
	for (const auto& mesh : m_meshes)
	{
		if (mesh)
		{
			mesh->Draw();
		}
	}
}

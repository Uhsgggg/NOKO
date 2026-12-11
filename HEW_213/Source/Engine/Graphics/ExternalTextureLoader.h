#pragma once

#include "Engine/Graphics/DirectX/Texture.h"

#include <assimp/material.h>

#include <Windows.h>
#include <memory>
#include <string>

// FBXが参照する外部テクスチャの読み込みを共通管理する
namespace ExternalTextureLoader
{
	//========================================
	// パスからファイル名だけを取り出す
	//========================================
	inline std::string GetFileName(const std::string& path)
	{
		// 最後の区切り文字を探す
		const std::size_t pos = path.find_last_of("/\\");

		// 区切り文字がなければそのまま返す
		if (pos == std::string::npos) return path;

		// 最後の区切り文字より後ろを返す
		// Assets/Textures/この部分→"t"exturename.pnd
		return path.substr(pos + 1);
	}

	//========================================
	// FBXが保存されているフォルダを取得する
	//========================================
	inline std::string GetFolder(const std::string& path)
	{
		// 最後の区切り文字を探す
		const std::size_t pos = path.find_last_of("/\\");

		// 区切り文字がなければそのまま返す
		if (pos == std::string::npos) return path;

		// 最後の区切り文字も含めて返す
		return path.substr(0, pos + 1);
	}

	//========================================
	// FBXのファイル名から拡張子を取り除く
	//========================================
	inline std::string GetModelName(const std::string& path)
	{
		// フォルダ部分を取り除く
		std::string name = GetFileName(path);

		// 最後の拡張子前のドットを探す
		const std::size_t pos = name.find_last_of('.');

		if (pos != std::string::npos)
		{
			// 拡張子部分を削除する
			name.erase(pos);
		}

		return name;
	}

	//========================================
	// 指定された外部ファイルが存在するか確認
	//========================================
	inline bool FileExists(const std::string& path)
	{
		// WindowsのAPIからファイル属性を取得する
		const DWORD attributes =
			GetFileAttributesA(path.c_str());

		// ファイルが存在し、フォルダではないか確認
		return attributes != INVALID_FILE_ATTRIBUTES &&
			(attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}

	//========================================
	// 参照パスから外部画像を探索して読み込む
	//========================================
	inline std::unique_ptr<Texture> LoadFromReference(
		const std::string& referencePath,
		const std::string& fbxPath,
		const char* textureKind)
	{
		// 参照パスが空なら読み込まない
		if (referencePath.empty()) return nullptr;

		// *0などはFBX内臓画像の識別子なので対象外
		if (referencePath[0] == '*')
		{
			const std::string message =
				"[NOKO Texture] Embeddedd reference is not supported: " +
				referencePath + "\n";

			OutputDebugStringA(message.c_str());

			return nullptr;
		}

		// 元のPCのパスから画像名だけを取り出す
		const std::string fileName = GetFileName(referencePath);
		// FBXが置かれているフォルダ
		const std::string folder = GetFolder(fbxPath);
		// FBXの拡張子を除いたモデル名
		const std::string modelName = GetModelName(fbxPath);

		if (fileName.empty())
		{
			return nullptr;
		}

		//========================================
		// 外部テクスチャの検索先
		//========================================

		// モデル専用フォルダを優先する
		// 別モデルの同名テクスチャを誤読しにくくする
		const std::string candidates[] =
		{
			"Assets/Textures/" + modelName + "/" + fileName,
			folder + fileName,
			folder + "Textures/" + fileName,
			folder + "sourceimages/" + fileName,
			"Assets/Textures/" + fileName,
			"Assets/Model/" + fileName
		};

		//========================================
		// 候補を順番に確認する
		//========================================
		for (const std::string& candidate : candidates)
		{
			// 存在しないファイルは読み込まない
			if (!FileExists(candidate)) continue;

			// テクスチャを作成する
			std::unique_ptr<Texture> texture(new Texture());

			// 既存のTexture::Createで画像を読み込む
			const HRESULT result = texture->Create(candidate.c_str());

			// GPUで使用できる状態なら返す
			if (SUCCEEDED(result) && texture->GetResource())
			{
				return texture;
			}
		}

		//========================================
		// 全ての候補で読み込みに失敗
		//========================================

		// VisualStudioのデバッグ出力に警告する
		const std::string message =
			std::string("[NOKO Texture] ") +
			textureKind + " failed: " + fileName +
			" (FBX: " + fbxPath + ")\n";

		OutputDebugStringA(message.c_str());

		// 画像が無くてもモデル自体の読み込みは継続する
		return nullptr;
	}

	//========================================
	// カラーテクスチャを読み込む
	//========================================
	inline std::unique_ptr<Texture> LoadColor(
		const aiMaterial* material,
		const std::string& fbxPath)
	{
		if (!material) return nullptr;

		aiString path;

		// 通常の拡散色テクスチャを探す
		// 存在しなければPBRの基本色を確認する
		if (material->GetTexture(
				aiTextureType_DIFFUSE, 0, &path) != AI_SUCCESS &&
			material->GetTexture(
				aiTextureType_BASE_COLOR, 0, &path) != AI_SUCCESS)
		{
			return nullptr;
		}

		// 共通の外部テクスチャ読み込み処理を呼ぶ
		return LoadFromReference(
			path.C_Str(),
			fbxPath,
			"Color"
		);
	}

	//========================================
	// ノーマルマップを読み込む
	//========================================
	inline std::unique_ptr<Texture> LoadNormal(
		const aiMaterial* material,
		const std::string& fbxPath)
	{
		if (!material)
		{
			return nullptr;
		}

		aiString path;

		// FBXに登録されているノーマルマップを取得する
		if (material->GetTexture(
			aiTextureType_NORMALS, 0, &path) != AI_SUCCESS)
		{
			return nullptr;
		}

		// カラーテクスチャと同じ検索処理を利用する
		return LoadFromReference(
			path.C_Str(),
			fbxPath,
			"Normal"
		);
	}
}
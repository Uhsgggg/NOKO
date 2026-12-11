#pragma once

#include "Engine/Graphics/ExternalTextureLoader.h"

#include <assimp/scene.h>
#include <assimp/material.h>

#include <Windows.h>
#include <algorithm>
#include <memory>
#include <string>

using namespace std;

// 従来の関数名を維持しながら外部ローダーを利用する
namespace NormalMapLoader
{
    // FBXマテリアルのノーマルマップを読み込む
    inline std::unique_ptr<Texture> Load(
        const aiScene* scene,
        const aiMaterial* material,
        const string& fbxPath,
        const string& manualPath = "")
    {
        // 今回は埋め込み画像を使用しない
        (void)scene;

        if (!material)
        {
            return nullptr;
        }

        // 手動パスが指定された場合はそちらを使用する
        if (!manualPath.empty())
        {
            return ExternalTextureLoader::LoadFromReference(
                manualPath,
                fbxPath,
                "Normal"
            );
        }

        // FBXのマテリアル情報から外部画像を読み込む
        return ExternalTextureLoader::LoadNormal(
            material,
            fbxPath
        );
    }
}
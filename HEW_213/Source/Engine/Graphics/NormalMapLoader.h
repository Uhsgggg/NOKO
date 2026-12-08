#pragma once

#include "Engine/Graphics/DirectX/Texture.h"

#include <assimp/scene.h>
#include <assimp/material.h>

#include <Windows.h>
#include <algorithm>
#include <memory>
#include <string>

namespace NormalMapLoader
{
    // FBXファイルのフォルダーを取得する
    inline std::string GetDirectory(
        const std::string& path)
    {
        const size_t pos =
            path.find_last_of("/\\");

        if (pos == std::string::npos)
        {
            return "";
        }

        return path.substr(0, pos + 1);
    }

    // パスの末尾にあるファイル名を取得する
    inline std::string GetFileName(
        const std::string& path)
    {
        const size_t pos =
            path.find_last_of("/\\");

        if (pos == std::string::npos)
        {
            return path;
        }

        return path.substr(pos + 1);
    }

    //========================================
    // FBXマテリアルのノーマルマップを読み込む
    //
    // manualPath:
    // Mayaからパスが書き出されない場合の
    // テスト用の任意指定パス
    //========================================
    inline std::unique_ptr<Texture> Load(
        const aiScene* scene,
        const aiMaterial* material,
        const std::string& fbxPath,
        const std::string& manualPath = "")
    {
        if (!scene || !material)
        {
            return nullptr;
        }

        aiString assimpPath;

        const bool hasMaterialNormal =
            material->GetTexture(
                aiTextureType_NORMALS,
                0,
                &assimpPath
            ) == AI_SUCCESS;

        // FBXにノーマルマップが登録されていない
        // かつ手動パスもないなら読み込まない
        if (!hasMaterialNormal && manualPath.empty())
        {
            return nullptr;
        }

        // テスト用パスがあれば、そちらを優先
        std::string texturePath =
            !manualPath.empty()
            ? manualPath
            : std::string(assimpPath.C_Str());

        std::unique_ptr<Texture> texture(
            new Texture()
        );

        HRESULT hr = E_FAIL;

        //====================================
        // FBX内蔵テクスチャを調べる
        //====================================

        const aiTexture* embedded = nullptr;

        if (manualPath.empty())
        {
            embedded =
                scene->GetEmbeddedTexture(
                    texturePath.c_str()
                );
        }

        if (embedded)
        {
            if (embedded->mHeight == 0)
            {
                // PNG/JPEGなどの圧縮画像
                hr = texture->CreateFromMemory(
                    embedded->pcData,
                    embedded->mWidth
                );
            }
            else
            {
                // 非圧縮のBGRA画像
                hr = texture->Create(
                    DXGI_FORMAT_B8G8R8A8_UNORM,
                    embedded->mWidth,
                    embedded->mHeight,
                    embedded->pcData
                );
            }
        }
        else
        {
            //=================================
            // 外部画像ファイルを読み込む
            //=================================

            // Windows形式の区切りを統一
            std::replace(
                texturePath.begin(),
                texturePath.end(),
                '\\',
                '/'
            );

            // まずFBXに保存されたパスを試す
            hr = texture->Create(
                texturePath.c_str()
            );

            // FBXと同じフォルダーから探す
            if (FAILED(hr))
            {
                const std::string path =
                    GetDirectory(fbxPath) +
                    texturePath;

                hr = texture->Create(
                    path.c_str()
                );
            }

            // パスの末尾のファイル名だけで探す
            if (FAILED(hr))
            {
                const std::string path =
                    GetDirectory(fbxPath) +
                    GetFileName(texturePath);

                hr = texture->Create(
                    path.c_str()
                );
            }

            // NOKOの共通モデルフォルダーも確認
            if (FAILED(hr))
            {
                const std::string path =
                    "Assets/Model/" +
                    GetFileName(texturePath);

                hr = texture->Create(
                    path.c_str()
                );
            }
        }

        //====================================
        // 読み込み結果を確認する
        //====================================

        if (FAILED(hr))
        {
            const std::string message =
                "Normal Map Load Failed:\n" +
                texturePath;

            MessageBoxA(
                nullptr,
                message.c_str(),
                "NOKO Normal Map Error",
                MB_OK | MB_ICONERROR
            );

            return nullptr;
        }

        return texture;
    }
}

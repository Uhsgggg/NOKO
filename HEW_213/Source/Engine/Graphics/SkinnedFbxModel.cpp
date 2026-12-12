#include "SkinnedFbxModel.h"

#include "Engine/Graphics/DirectX/DirectX.h"
#include "Engine/Graphics/DirectX/ShaderList.h"
#include "Engine/Graphics/NormalMapLoader.h"
#include "Engine/Graphics/ExternalTextureLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>
#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cfloat>
#include <functional>
#include <utility>

using namespace DirectX;
using namespace std;

namespace
{
	// AnimeVS.hlslと同じ順序・型・サイズにする
    struct SkinVertex
    {
        XMFLOAT3 position;       // 12byte
        XMFLOAT3 normal;         // 12byte
        XMFLOAT2 uv;             //  8byte
        XMFLOAT4 color;          // 16byte

        float weights[4];        // 16byte
        unsigned int indices[4]; // 16byte
    };

    static_assert(sizeof(SkinVertex) == 80,
        "SkinVertex : 80byteであること");

    void ShowError(const string& message)
    {
        // モデル読み込みなどの失敗時のみ通知する
        MessageBox(nullptr, message.c_str(),
            "Skinned FBX Error", MB_OK | MB_ICONERROR);
    }

    // Assimpは列ベクトル形式、
    // NOKOのDirectXMathは行ベクトル形式。
    // Assimpの変換を転置してから使用する。
    XMMATRIX ToRowMatrix(const aiMatrix4x4& m)
    {
        return XMMatrixSet(
            m.a1, m.b1, m.c1, m.d1,
            m.a2, m.b2, m.c2, m.d2,
            m.a3, m.b3, m.c3, m.d3,
            m.a4, m.b4, m.c4, m.d4);
    }

    XMFLOAT3 ToFloat3(const aiVector3D& v)
    {
        return XMFLOAT3(v.x, v.y, v.z);
    }

    XMFLOAT4 ToFloat4(const aiQuaternion& q)
    {
        return XMFLOAT4(q.x, q.y, q.z, q.w);
    }

    template <typename Key>
    size_t UpperKeyIndex(const vector<Key>& keys, float t)
    {
        return static_cast<size_t>
            (upper_bound(keys.begin(), keys.end(), t,
                [](float time, const Key& key)
                { 
                    return time < key.time; 
                }
        ) - keys.begin());
    }

    template <typename VecKeyType>
    XMVECTOR SampleVector(
        const vector<VecKeyType>& keys,
        float t, FXMVECTOR fallback)
    {
        if (keys.empty()) return fallback;

        if (keys.size() == 1 || t <= keys.front().time)
        {
            return XMLoadFloat3(&keys.front().value);
        }

        if (t >= keys.back().time)
        {
            return XMLoadFloat3(&keys.back().value);
        }

        const size_t hi = UpperKeyIndex(keys, t);
        const size_t lo = hi - 1;
        const float dt = keys[hi].time - keys[lo].time;
        const float rate = dt > 0 ? (t - keys[lo].time) / dt : 0.0f;

        return XMVectorLerp(XMLoadFloat3(&keys[lo].value),
                            XMLoadFloat3(&keys[hi].value), rate);
    }

    template <typename RotKeyType>
    XMVECTOR SampleRotation(
        const vector<RotKeyType>& keys,
        float t, FXMVECTOR fallback)
    {
        if (keys.empty()) return fallback;

        if (keys.size() == 1 || t <= keys.front().time)
        {
            return XMQuaternionNormalize(
                    XMLoadFloat4(&keys.front().value));
        }

        if (t >= keys.back().time)
        {
            return XMQuaternionNormalize(
                    XMLoadFloat4(&keys.back().value));
        }

        const size_t hi = UpperKeyIndex(keys, t);
        const size_t lo = hi - 1;
        const float dt = keys[hi].time - keys[lo].time;
        const float rate = dt > 0 ? (t - keys[lo].time) / dt : 0.0f;

        return XMQuaternionSlerp(XMLoadFloat4(&keys[lo].value),
                                 XMLoadFloat4(&keys[hi].value), rate);
    }
}

// モデルの頂点・ボーン・ウェイトを読み込む
bool SkinnedFbxModel::Load(const string& fbxPath)
{
    m_nodes.clear();
    m_nodeLookup.clear();
    m_meshes.clear();
    m_materials.clear();
    m_clips.clear();

    Assimp::Importer importer;

    // FBXの補助ノードを生成せず、変換情報を統合する
    importer.SetPropertyBool(
        AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS,
        false
    );

    // Assimpの読み込み設定
    const unsigned int flags =
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_GenNormals |
        aiProcess_LimitBoneWeights |
        aiProcess_ConvertToLeftHanded;

    // 注意：aiProcess_PreTransformVerticesは使用しない。
    // 使用するとボーン階層が失われ、スキニングできなくなる。
    const aiScene* scene = importer.ReadFile(fbxPath, flags);
    if (!scene || !scene->mRootNode || !scene->HasMeshes())
    {
        ShowError("ボーン付きFBXの読み込み失敗:\n" + fbxPath +
            "\n" + importer.GetErrorString());
        return false;
    }

    // 読み込んだモデルの頂点数と面数を確認する
    unsigned int totalVertices = 0;
    unsigned int totalFaces = 0;

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        const aiMesh* mesh = scene->mMeshes[i];

        totalVertices += mesh->mNumVertices;
        totalFaces += mesh->mNumFaces;
    }

    // Visual Studioの出力ウィンドウに表示する
    const std::string debugMessage =
        "FBX Vertex Count : " + std::to_string(totalVertices) +
        "\nFBX Face Count : " + std::to_string(totalFaces) + "\n";

    OutputDebugStringA(debugMessage.c_str());

    // 階層更新を簡単にするため、ノードを親より先に登録する
    function<void(aiNode*, int)> addNode;

    addNode = [&](aiNode* source, int parent)
        {
            const unsigned int index = 
                static_cast<unsigned int>(m_nodes.size());

            Node node;
            
            node.name = source->mName.C_Str();
            node.parent = parent;
            
            const XMMATRIX local = ToRowMatrix(source->mTransformation);
            
            XMStoreFloat4x4(&node.bindLocal, local);
            
            XMVECTOR scale, rotation, translation;
            
            if (XMMatrixDecompose(&scale, &rotation, &translation, local))
            {
                XMStoreFloat3(&node.bindPosition, translation);
                XMStoreFloat4(&node.bindRotation, XMQuaternionNormalize(rotation));
                XMStoreFloat3(&node.bindScale, scale);
            }

            m_nodeLookup[node.name] = index;
            m_nodes.push_back(node);
            
            for (unsigned int c = 0; c < source->mNumChildren; ++c)
            {
                addNode(source->mChildren[c], static_cast<int>(index));
            }
        };

    addNode(scene->mRootNode, -1);
    
    XMStoreFloat4x4(&m_inverseRoot,
        XMMatrixInverse(nullptr, 
            ToRowMatrix(scene->mRootNode->mTransformation)));

    // マテリアル：通常のNOKOと同じ色・テクスチャ方式を使う
    m_materials.resize(scene->mNumMaterials);

    for (unsigned int i = 0; i < scene->mNumMaterials; ++i)
    {
        const aiMaterial* source = scene->mMaterials[i];

        MaterialEntry& target = m_materials[i];

        //========================================
        // ボーン付きモデルのノーマルマップ
        //========================================

        target.normalTexture =
            NormalMapLoader::Load(
                scene,
                source,
                fbxPath
            );
        
        target.material.diffuse = XMFLOAT4(1, 1, 1, 1);
        target.material.ambient = XMFLOAT4(.3f, .3f, .3f, 1);
        target.material.specular = XMFLOAT4(0, 0, 0, 16);
        target.material.pTexture = nullptr;
        
        aiColor3D color;
        
        if (source->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
        {
            target.material.diffuse = 
                XMFLOAT4(color.r, color.g, color.b, 1);
        }
        if (source->Get(AI_MATKEY_COLOR_AMBIENT, color) == AI_SUCCESS)
        {
            target.material.ambient = 
                XMFLOAT4(color.r, color.g, color.b, 1);
        }
        if (source->Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS)
        {
            target.material.specular = 
                XMFLOAT4(color.r, color.g, color.b, 16);
        }

        //========================================
        // 外部カラーテクスチャを読み込む
        //========================================

        // 通常FBXと同じ共通ローダーを使う
        target.texture =
            ExternalTextureLoader::LoadColor(
                source,
                fbxPath
            );

        // 読み込みに成功した画像をマテリアルへ設定する
        target.material.pTexture =
            target.texture.get();
    }

    // 各メッシュの頂点に、最大4本のボーンウェイトを格納する
    for (unsigned int meshIndex = 0; 
         meshIndex < scene->mNumMeshes; ++meshIndex)
    {
        const aiMesh* source = scene->mMeshes[meshIndex];
        if (!source || !source->HasPositions()) continue;
        
        if (source->mNumBones > MaxBonesPerMesh)
        {
            ShowError("1メッシュのボーン数が200を超えています: " + fbxPath);
            return false;
        }

        vector<SkinVertex> vertices(source->mNumVertices, SkinVertex{});
        vector<vector<pair<unsigned int, float>>> influences(source->mNumVertices);
        
        Mesh mesh;
        mesh.materialIndex = source->mMaterialIndex;
        
        for (unsigned int i = 0; i < source->mNumVertices; ++i)
        {
            vertices[i].position = ToFloat3(source->mVertices[i]);
            
            vertices[i].normal = source->HasNormals()
                ? ToFloat3(source->mNormals[i]) : XMFLOAT3(0, 1, 0);

            vertices[i].uv = source->HasTextureCoords(0)
                ? XMFLOAT2(source->mTextureCoords[0][i].x,
                    source->mTextureCoords[0][i].y)
                : XMFLOAT2(0, 0);
            
            vertices[i].color = source->HasVertexColors(0)
                ? XMFLOAT4(source->mColors[0][i].r, source->mColors[0][i].g,
                    source->mColors[0][i].b, source->mColors[0][i].a)
                : XMFLOAT4(1, 1, 1, 1);
        }

        for (unsigned int boneIndex = 0;
             boneIndex < source->mNumBones; ++boneIndex)
        {
            const aiBone* bone = source->mBones[boneIndex];
            const auto node = m_nodeLookup.find(bone->mName.C_Str());
            
            if (node == m_nodeLookup.end())
            {
                ShowError("ボーン名に対応するノードがありません: " +
                    string(bone->mName.C_Str()));
                return false;
            }

            Bone result;
            result.nodeIndex = node->second;
            
            XMStoreFloat4x4(&result.offset, ToRowMatrix(bone->mOffsetMatrix));
            mesh.bones.push_back(result);
            
            for (unsigned int i = 0; i < bone->mNumWeights; ++i)
            {
                const aiVertexWeight& w = bone->mWeights[i];
                if (w.mVertexId < influences.size())
                {
                    influences[w.mVertexId].push_back({ boneIndex, w.mWeight });
                }
            }
        }

        // ボーンがないメッシュでも、最初のボーンに重み1で描く
        if (mesh.bones.empty())
        {
            Bone bind;
            bind.nodeIndex = 0;
            XMStoreFloat4x4(&bind.offset, XMMatrixIdentity());
            mesh.bones.push_back(bind);
        }

        for (size_t v = 0; v < vertices.size(); ++v)
        {
            auto& list = influences[v];
            sort(list.begin(), list.end(),
                    [](const pair<unsigned int, float>& a,
                       const pair<unsigned int, float>& b)
                    {
                        return a.second > b.second;
                    }
                );

            const size_t limit = (min)(size_t(4), list.size());
            float total = 0.0f;
            
            for (size_t k = 0; k < limit; ++k)
            {
                total += list[k].second;
            }

            if (total <= 0)
            {
                vertices[v].indices[0] = 0;
                vertices[v].weights[0] = 1;
            }
            else
            {
                for (size_t k = 0; k < limit; ++k)
                {
                    vertices[v].indices[k] = list[k].first;
                    vertices[v].weights[k] = list[k].second / total;
                }
            }
        }

        vector<unsigned int> indices;
        indices.reserve(source->mNumFaces * 3);
        
        for (unsigned int f = 0; f < source->mNumFaces; ++f)
        {
            const aiFace& face = source->mFaces[f];

            if (face.mNumIndices != 3) continue;
            
            indices.insert(indices.end(), face.mIndices, face.mIndices + 3);
        }

        if (indices.empty()) continue;
        
        // ========================================
        // ボーン別AABBを作成する
        //
        // FBX読み込み時に1回だけ実行。
        // 毎フレーム全頂点を調べないための前処理。
        // ========================================
        
        // ボーンの数だけAABBを用意
        mesh.influenceBounds.resize(mesh.bones.size());

        // すべての頂点を確認する
        for (const SkinVertex& vertex : vertices)
        {
            // NOKOのスキニングは最大4ボーン
            for (int slot = 0; slot < 4; ++slot)
            {
                // このボーンから影響を受けない頂点は除外
                if (vertex.weights[slot] <= 0.0f) continue;

                // 頂点に設定されたボーン番号
                const unsigned int boneIndex =
                    vertex.indices[slot];

                // 不正なボーン番号がないか確認
                if (boneIndex >= mesh.influenceBounds.size())
                {
                    ShowError(
                        "ボーン別AABBの生成に失敗しました。\n"
                        "頂点のボーン番号が不正です。"
                    );

                    return false;
                }

                BoneBounds& bound =
                    mesh.influenceBounds[boneIndex];

                const XMFLOAT3& position =
                    vertex.position;

                // 最初の頂点なら最小・最大を同じ位置にする
                if (!bound.valid)
                {
                    bound.min = position;
                    bound.max = position;
                    bound.valid = true;

                    continue;
                }

                //====================================
                // 各軸の最小座標を更新
                //====================================

                bound.min.x = (min)(bound.min.x, position.x);
                bound.min.y = (min)(bound.min.y, position.y);
                bound.min.z = (min)(bound.min.z, position.z);

                //====================================
                // 各軸の最大座標を更新
                //====================================

                bound.max.x = (max)(bound.max.x, position.x);
                bound.max.y = (max)(bound.max.y, position.y);
                bound.max.z = (max)(bound.max.z, position.z);
            }
        }

        MeshBuffer::Description desc = {};
        desc.pVtx = vertices.data();
        desc.vtxSize = sizeof(SkinVertex);
        desc.vtxCount = static_cast<UINT>(vertices.size());
        desc.pIdx = indices.data();
        desc.idxSize = sizeof(unsigned int);
        desc.idxCount = static_cast<UINT>(indices.size());
        desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        desc.isWrite = false;
        mesh.buffer.reset(new MeshBuffer());
        if (FAILED(mesh.buffer->Create(desc)))
        {
            ShowError("ボーン付きFBXのMeshBuffer生成失敗: " + fbxPath);
            return false;
        }

        m_meshes.push_back(move(mesh));
    }

    if (m_meshes.empty())
    {
        ShowError("描画可能なメッシュがありません: " + fbxPath);
        return false;
    }

    return true;
}

// FBXからモーションのキーフレームを追加
// ...Model_anime.cpp
bool SkinnedFbxModel::AddClip(
    const string& clipName,
    const string& fbxPath,
    unsigned int animationIndex)     
{
    if (m_clips.find(clipName) != m_clips.end()) return true;
    if (m_nodes.empty()) return false;

    Assimp::Importer importer;

    // モデル読み込み時と同じ変換方式を使用する
    importer.SetPropertyBool(
        AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS,
        false
    );
    
    const unsigned int flags = aiProcess_ConvertToLeftHanded;
    const aiScene* scene = importer.ReadFile(fbxPath, flags);
    
    if (!scene || animationIndex >= scene->mNumAnimations)
    {
        ShowError("FBX内に指定されたアニメーションがありません:\n" + fbxPath);
        return false;
    }

    // AssimpのaiAnimationに用意されている変数
    // 
    // mTicksPerSecond … 1秒当たりのTicks
    // mDuration … アニメーションの長さ(Ticks)
    // mNumChannels … アニメーション対象のノード数
    // mChannels … 各ノードのキーフレーム
    // ※ここでのTicksはAssimpのTicks。1フレーム1Ticksに相当する。
    //   AssimpのFBXConverter.cppにて、MayaのTicksからフレームのTicksに
    //   変換する処理が実装されている。
    const aiAnimation* anime = scene->mAnimations[animationIndex];
    const double ticksPerSecond = anime->mTicksPerSecond > 0
                                  ? anime->mTicksPerSecond 
                                  : 25.0;
    Clip clip;
    clip.duration = static_cast<float>(anime->mDuration / ticksPerSecond);
    
    for (unsigned int i = 0; i < anime->mNumChannels; ++i)
    {
        const aiNodeAnim* source = anime->mChannels[i];
        const auto it = m_nodeLookup.find(source->mNodeName.C_Str());

        if (it == m_nodeLookup.end()) continue;

        Channel channel;
        channel.nodeIndex = it->second;

        for (unsigned int k = 0; k < source->mNumPositionKeys; ++k)
        {
            const aiVectorKey& key = source->mPositionKeys[k];
            channel.positions.push_back(
                {
                    static_cast<float>(key.mTime / ticksPerSecond),
                                       ToFloat3(key.mValue) 
                }
            );
        }

        for (unsigned int k = 0; k < source->mNumRotationKeys; ++k)
        {
            const aiQuatKey& key = source->mRotationKeys[k];
            channel.rotations.push_back(
                { 
                    static_cast<float>(key.mTime / ticksPerSecond),
                                       ToFloat4(key.mValue) 
                }
            );
        }

        for (unsigned int k = 0; k < source->mNumScalingKeys; ++k)
        {
            const aiVectorKey& key = source->mScalingKeys[k];
            channel.scales.push_back(
                {
                    static_cast<float>(key.mTime / ticksPerSecond),
                                       ToFloat3(key.mValue) 
                }
            );
        }

        clip.channels.push_back(move(channel));
    }

    if (clip.channels.empty())
    {
        ShowError("ボーン名が一致するアニメーションチャンネルがありません:\n" + fbxPath);
        return false;
    }

    if (clip.duration <= 0.0f)
    {
        clip.duration = 1.0f / 30.0f;
    }

    m_clips.emplace(clipName, move(clip));

    return true;
}

bool SkinnedFbxModel::HasClip(const string& name) const
{
    return m_clips.find(name) != m_clips.end();
}

float SkinnedFbxModel::GetDuration(const string& name) const
{
    const auto it = m_clips.find(name);
    return it == m_clips.end() ? 0.0f : it->second.duration;
}

// 指定時刻の各ボーンの姿勢を計算
void SkinnedFbxModel::Evaluate(
    const string& clipName,
    float timeSeconds,
    SkinnedPose& outPose) const
{
    const auto clipIt = m_clips.find(clipName);
    const Clip* clip = clipIt != m_clips.end() ? &clipIt->second : nullptr;

    outPose.globalMatrices.resize(m_nodes.size());

    // どのチャンネルがどのノードに対応するかを準備
    vector<const Channel*> nodeChannels(m_nodes.size(), nullptr);
    if (clip)
        for (const Channel& channel : clip->channels)
            nodeChannels[channel.nodeIndex] = &channel;

    // 親ノードを先に登録したので、前から順に計算できる
    for (size_t i = 0; i < m_nodes.size(); ++i)
    {
        const Node& node = m_nodes[i];
        XMMATRIX local = XMLoadFloat4x4(&node.bindLocal);

        const Channel* channel = nodeChannels[i];

        if (channel)
        {
            const XMVECTOR p = SampleVector(channel->positions, timeSeconds,
                XMLoadFloat3(&node.bindPosition));

            const XMVECTOR r = SampleRotation(channel->rotations, timeSeconds,
                XMLoadFloat4(&node.bindRotation));

            const XMVECTOR s = SampleVector(channel->scales, timeSeconds,
                XMLoadFloat3(&node.bindScale));

            local = XMMatrixScalingFromVector(s) *
                    XMMatrixRotationQuaternion(r) *
                    XMMatrixTranslationFromVector(p);
        }

        const XMMATRIX parent = node.parent >= 0
            ? XMLoadFloat4x4(&outPose.globalMatrices[node.parent])
            : XMMatrixIdentity();

        XMStoreFloat4x4(&outPose.globalMatrices[i], local * parent);
    }
}

//========================================
// アニメーション後のモデル全体のAABBを計算
//
// 各ボーンに影響される頂点範囲を
// 現在のスキニング行列で変換し、
// 全メッシュ・全ボーンの範囲を合成する。
//========================================
bool SkinnedFbxModel::GetAnimatedLocalBounds(
    const SkinnedPose& pose,
    XMFLOAT3& outMin,
    XMFLOAT3& outMax) const
{
    // ボーン姿勢の数が正しくない場合
    if (pose.globalMatrices.size() != m_nodes.size())
    {
        return false;
    }

    // AABBの初期値
    XMFLOAT3 boundsMin(FLT_MAX, FLT_MAX, FLT_MAX);
    XMFLOAT3 boundsMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    // 1つでも有効なAABBを計算できたか
    bool hasBounds = false;

    // モデルのルート変換を除去する行列
    const XMMATRIX rootInverse =
        XMLoadFloat4x4(&m_inverseRoot);

    //========================================
    // メッシュごとに処理する
    //========================================

    for (const Mesh& mesh : m_meshes)
    {
        // 配列の対応が壊れていないか確認
        if (mesh.bones.size() !=
            mesh.influenceBounds.size())
        {
            return false;
        }

        //====================================
        // ボーンごとに処理する
        //====================================

        for (size_t i = 0; i < mesh.bones.size(); ++i)
        {
            const BoneBounds& bound =
                mesh.influenceBounds[i];

            // 影響を受ける頂点がないボーンは除外
            if (!bound.valid) continue;

            const Bone& bone = mesh.bones[i];

            if (bone.nodeIndex >=
                pose.globalMatrices.size())
            {
                return false;
            }

            //====================================
            // 現在のスキニング行列を計算
            //====================================

            // バインド姿勢へ戻す行列
            const XMMATRIX offset =
                XMLoadFloat4x4(&bone.offset);

            // 現在のボーン姿勢
            const XMMATRIX global =
                XMLoadFloat4x4(
                    &pose.globalMatrices[bone.nodeIndex]
                );

            // AnimeVSと同じ変換
            // 行ベクトル：offset × global × rootInverse
            const XMMATRIX skinMatrix =
                offset * global * rootInverse;

            //====================================
            // ボーン別AABBの8隅を変換
            //====================================

            for (int corner = 0; corner < 8; ++corner)
            {
                // 0～7のビットを使い
                // min/maxから8隅を組み立てる
                const float x = (corner & 1)
                    ? bound.max.x : bound.min.x;

                const float y = (corner & 2)
                    ? bound.max.y : bound.min.y;

                const float z = (corner & 4)
                    ? bound.max.z : bound.min.z;

                const XMVECTOR position =
                    XMVectorSet(x, y, z, 1.0f);

                // 現在のボーン変形を適用
                const XMVECTOR transformed =
                    XMVector3TransformCoord(
                        position,
                        skinMatrix
                    );

                const float px = XMVectorGetX(transformed);
                const float py = XMVectorGetY(transformed);
                const float pz = XMVectorGetZ(transformed);

                // 異常値の場合は計算失敗
                if (!isfinite(px) ||
                    !isfinite(py) ||
                    !isfinite(pz))
                {
                    return false;
                }

                //=================================
                // モデル全体の最小値を更新
                //=================================

                boundsMin.x = (min)(boundsMin.x, px);
                boundsMin.y = (min)(boundsMin.y, py);
                boundsMin.z = (min)(boundsMin.z, pz);

                //=================================
                // モデル全体の最大値を更新
                //=================================

                boundsMax.x = (max)(boundsMax.x, px);
                boundsMax.y = (max)(boundsMax.y, py);
                boundsMax.z = (max)(boundsMax.z, pz);

                hasBounds = true;
            }
        }
    }

    // 正常な範囲が1つもなかった場合
    if (!hasBounds)
    {
        return false;
    }

    // 計算結果を呼び出し元へ渡す
    outMin = boundsMin;
    outMax = boundsMax;

    return true;
}

// ボーン行列をGPUへ送る形式に変換
void SkinnedFbxModel::BuildPalette(
    const Mesh& mesh, const SkinnedPose& pose,
    XMFLOAT4X4(&outBones)[200]) const
{
    // モデルのルート変換を取り除くための行列
    const XMMATRIX rootInverse = XMLoadFloat4x4(&m_inverseRoot);

    for (unsigned int i = 0; i < 200; ++i)
    {
        XMStoreFloat4x4(&outBones[i], XMMatrixIdentity());
    }

    for (unsigned int i = 0; i < mesh.bones.size(); ++i)
    {
        const Bone& bone = mesh.bones[i];
        
        if (bone.nodeIndex >= pose.globalMatrices.size()) continue;
        // モデルが最初にスキニングされた状態を基準へ戻すための情報
        const XMMATRIX offset = 
                        XMLoadFloat4x4(&bone.offset);
        // アニメーションによって現在どこにボーンがあるかを表す
        const XMMATRIX global = 
                        XMLoadFloat4x4(&pose.globalMatrices[bone.nodeIndex]);
        // 行ベクトル：offset × global × rootInverse
        const XMMATRIX skin = offset * global * rootInverse;
        // HLSLのfloat4x4に合わせて転置して書き込む
        XMStoreFloat4x4(&outBones[i], XMMatrixTranspose(skin));
    }
}

void SkinnedFbxModel::DrawInternal(
    const SkinnedPose& pose, const XMFLOAT4X4& world,
    const XMFLOAT4X4& view, const XMFLOAT4X4& projection,
    const XMFLOAT4* tint) const
{
    if (pose.globalMatrices.size() != m_nodes.size()) return;

    XMFLOAT4X4 wvp[3] = 
    { 
        world,
        view,
        projection
    };

    ShaderList::SetWVP(wvp);
    VertexShader* vs = ShaderList::GetVS(ShaderList::VS_ANIME);

    if (!vs) return;

    // マスク描画の場合は、呼び出し元のPSを使用する
    PixelShader* ps = nullptr;

    if (tint)
    {
        // 通常描画では共通設定からPSを取得する
        ps = ShaderList::GetPS(ShaderList::ResolveModelShader(false));
        if (!ps) return;
    }

    // トゥーン描画が選択されているか確認する
    static bool useToonRamp =
        ShaderList::GetGlobalModelShader() == ShaderList::PS_TOON;

    // ランプテクスチャの読み込み状態を保持する
    static Texture toonRampTexture;
    static bool rampAttempted = false;
    static bool rampLoaded = false;

    // 通常描画且つトゥーン描画の場合だけ読み込む
    if (tint && useToonRamp && !rampAttempted)
    {
        rampAttempted = true;
        rampLoaded = SUCCEEDED(toonRampTexture.Create(
            "Assets/Shaders/ToonRamp.png"
        ));

        if (!rampLoaded)
        {
            ShowError("ToonRamp.pngが読み込めません。");
        }
    }

    if (tint && useToonRamp && !rampLoaded) return;

    for (const Mesh& mesh : m_meshes)
    {
        // 200個分の初期化済み行列を渡す（未初期化データを送らない）
        XMFLOAT4X4 palette[200];
        BuildPalette(mesh, pose, palette);
        ShaderList::SetBones(palette);

        vs->Bind();

        if (ps)
        {
            Model::Material material = {};

            if (mesh.materialIndex < m_materials.size())
            {
                material = m_materials[mesh.materialIndex].material;
            }
            else
            {
                material.diffuse = XMFLOAT4(1, 1, 1, 1);
                material.ambient = XMFLOAT4(.3f, .3f, .3f, 1);
                material.specular = XMFLOAT4(0, 0, 0, 16);
                material.pTexture = nullptr;
            }

            material.diffuse.x *= tint->x;
            material.diffuse.y *= tint->y;
            material.diffuse.z *= tint->z;
            material.diffuse.w *= tint->w;

            ShaderList::SetMaterial(material);

            //========================================
            // ボーン付きモデルのノーマルマップ設定
            //========================================

            Texture* normalTexture = nullptr;

            if (mesh.materialIndex < m_materials.size())
            {
                normalTexture =
                    m_materials[mesh.materialIndex]
                    .normalTexture.get();
            }

            // ノーマルマップが存在するか確認する
            const bool hasNormal =
                normalTexture && normalTexture->GetResource();
            // 共通設定からシェーダーを決定する
            ps = ShaderList::GetPS(
                ShaderList::ResolveModelShader(hasNormal));

            if (!ps) return;

            // ノーマルマップ情報を設定する
            // ボーン付きモデルでは緑チャンネルを反転させる
            ShaderList::SetNormalMap(
                normalTexture,
                1.0f,
                true
            );

            // ピクセルシェーダーを設定する
            ps->Bind();

            // トゥーン描画のときだけランプテクスチャを設定する
            ID3D11ShaderResourceView* ramp = 
                useToonRamp ? toonRampTexture.GetResource() : nullptr;

            GetContext()->PSSetShaderResources(1, 1, &ramp);
        }

        mesh.buffer->Draw();
    }

    // 通常描画の終了時にノーマルマップを解除する
    if (tint)
    {
        ShaderList::SetNormalMap(nullptr);
    }
}

// AnimeVSとToonPSでモデルを描画
void SkinnedFbxModel::Draw(
    const SkinnedPose& pose, const XMFLOAT4X4& world,
    const XMFLOAT4X4& view, const XMFLOAT4X4& projection,
    const XMFLOAT4& tint) const
{
    DrawInternal(pose, world, view, projection, &tint);
}

// アニメーション後の形状で輪郭用マスクを描画
void SkinnedFbxModel::DrawMask(
    const SkinnedPose& pose, 
    const XMFLOAT4X4& world, 
    const XMFLOAT4X4& view, 
    const XMFLOAT4X4& projection) const
{
    DrawInternal(pose, world, view, projection, nullptr);
}

void SkinnedAnimator::SetModel(const shared_ptr<SkinnedFbxModel>& model)
{
    m_model = model;
    m_time = 0;
    m_currentClip.clear();
    m_defaultClip.clear();

    if (m_model)
    {
        m_model->Evaluate("", 0, m_pose);
    }
    else
    {
        m_pose.globalMatrices.clear();
    }
}

void SkinnedAnimator::SetDefaultClip(const string& clipName)
{
    if (m_model && m_model->HasClip(clipName))
    {
        m_defaultClip = clipName;
    }
}

bool SkinnedAnimator::Play(
    const string& clipName,
    bool loop, float speed, bool restart)
{
    if (!m_model ||
        !m_model->HasClip(clipName) ||
        speed <= 0)
    {
        return false;
    }
    if (!restart &&
        clipName == m_currentClip &&
        m_loop == loop)
    {
        return true;
    }
    // 再生状態を変更
    m_currentClip = clipName;
    m_loop = loop;
    m_speed = speed;
    m_time = 0;
    // 最初の姿勢を計算
    m_model->Evaluate(m_currentClip, m_time, m_pose);

    return true;
}

void SkinnedAnimator::Update(float deltaTime)
{
    if (!m_model ||
        m_currentClip.empty() ||
        deltaTime <= 0)
    {
        return;
    }
    // 現在のモーションの長さ
    const float duration = m_model->GetDuration(m_currentClip);
    
    if (duration <= 0) return;

    // 再生時間を進める
    m_time += deltaTime * m_speed;
    
    if (m_loop)
    {
        //再生時間が一周したら先頭へ戻す
        m_time = fmod(m_time, duration);
    }
    else if (m_time >= duration)
    {
        // ループしないモーションは終端で止める
        m_time = duration;

        m_model->Evaluate(m_currentClip, m_time, m_pose);
        // 待機モーションが設定されていれば戻る
        if (!m_defaultClip.empty() && m_defaultClip != m_currentClip)
        {
            Play(m_defaultClip, true);
        }

        return;
    }
    // 現在時刻の姿勢を計算する
    m_model->Evaluate(m_currentClip, m_time, m_pose);
}
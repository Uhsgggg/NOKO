// ボーン付きFBXの描画データとアニメーションデータ
// シーン内で同じモデルを使う複数オブジェクトが
// 共有してよいデータを保持する。

#pragma once

#include "Engine/Graphics/Model.h"
#include "Engine/Graphics/DirectX/MeshBuffer.h"
#include "Engine/Graphics/DirectX/Texture.h"

#include <DirectXMath.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct SkinnedPose
{
    // 各ノードのモデル空間での姿勢（行ベクトル用、転置前）
    std::vector<DirectX::XMFLOAT4X4> globalMatrices;
};

class SkinnedFbxModel
{
public:
    static constexpr unsigned int MaxBonesPerMesh = 200;

    // ボーン・スキニング情報を残してメッシュを読み込む
    bool Load(const std::string& fbxPath);

    // 同じ骨格のFBXからアニメーションを追加する
    // 例：AddClip("Idle", "Assets/Model/Boss_Idle.fbx");
    bool AddClip(
        const std::string& clipName,
        const std::string& fbxPath,
        unsigned int animationIndex = 0);

    bool HasClip(const std::string& clipName) const;
    float GetDuration(const std::string& clipName) const;
    void Evaluate(
        const std::string& clipName,
        float timeSeconds,
        SkinnedPose& outPose) const;

    // 現在のボーン姿勢を基に、
    // アニメーション後のモデル全体を囲むAABBを計算する。
    //
    // outMin : AABBの最小座標
    // outMax : AABBの最大座標
    //
    // 正常に計算できた場合はtrueを返す。
    bool GetAnimatedLocalBounds(
        const SkinnedPose& pose,
        DirectX::XMFLOAT3& outMin,
        DirectX::XMFLOAT3& outMax) const;

    // 通常の4段階ToonPSで描画する
    void Draw(
        const SkinnedPose& pose,
        const DirectX::XMFLOAT4X4& world,
        const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection,
        const DirectX::XMFLOAT4& tint) const;

    // SilhouetteOutlineRendererのマスクPSが設定済みの状態で呼ぶ
    void DrawMask(
        const SkinnedPose& pose,
        const DirectX::XMFLOAT4X4& world,
        const DirectX::XMFLOAT4X4& view,
        const DirectX::XMFLOAT4X4& projection) const;

private:
    struct Node
    {
        std::string name;
        int parent = -1;
        DirectX::XMFLOAT4X4 bindLocal = {};
        DirectX::XMFLOAT3 bindPosition = {};
        DirectX::XMFLOAT4 bindRotation = { 0, 0, 0, 1 };
        DirectX::XMFLOAT3 bindScale = { 1, 1, 1 };
    };

    struct Bone
    {
        unsigned int nodeIndex = 0;
        DirectX::XMFLOAT4X4 offset = {};
    };

    //========================================
    // 1本のボーンが影響する頂点のAABB
    //========================================
    struct BoneBounds
    {
        // ボーンの影響を受ける頂点の最小位置
        DirectX::XMFLOAT3 min = {};

        // ボーンの影響を受ける頂点の最大位置
        DirectX::XMFLOAT3 max = {};

        // 有効な頂点が存在するか
        bool valid = false;
    };

    struct Mesh
    {
        // メッシュの頂点・インデックスバッファ
        std::unique_ptr<MeshBuffer> buffer;

        // メッシュで使用するボーン一覧
        std::vector<Bone> bones;

        // 各ボーンが影響する頂点範囲
        // bonesと同じ添字で対応する
        std::vector<BoneBounds> influenceBounds;

        // マテリアル番号
        unsigned int materialIndex = 0;
    };

    struct MaterialEntry
    {
        // 既存のマテリアル
        Model::Material material = {};

        // カラーテクスチャ
        std::unique_ptr<Texture> texture;

        // ノーマルマップ
        std::unique_ptr<Texture> normalTexture;
    };

    struct VecKey
    {
        float time = 0.0f;
        DirectX::XMFLOAT3 value = {};
    };

    struct RotKey
    {
        float time = 0.0f;
        DirectX::XMFLOAT4 value = { 0, 0, 0, 1 };
    };

    struct Channel
    {
        unsigned int nodeIndex = 0;
        std::vector<VecKey> positions;
        std::vector<RotKey> rotations;
        std::vector<VecKey> scales;
    };

    struct Clip
    {
        float duration = 0.0f;
        std::vector<Channel> channels;
    };

    std::vector<Node> m_nodes;
    std::unordered_map<std::string, unsigned int> m_nodeLookup;
    std::vector<Mesh> m_meshes;
    std::vector<MaterialEntry> m_materials;
    std::unordered_map<std::string, Clip> m_clips;
    DirectX::XMFLOAT4X4 m_inverseRoot = {};

    void BuildPalette(const Mesh& mesh,
                      const SkinnedPose& pose,
                      DirectX::XMFLOAT4X4(&outBones)[200]) const;
    void DrawInternal(const SkinnedPose& pose,
                      const DirectX::XMFLOAT4X4& world,
                      const DirectX::XMFLOAT4X4& view,
                      const DirectX::XMFLOAT4X4& projection,
                      const DirectX::XMFLOAT4* tint) const;
};

// 再生時間・現在のモーションはオブジェクト単位で持つ
// 1つのSkinnedFbxModelを共有しても、
// 各敵は異なる姿勢で再生できる。
class SkinnedAnimator
{
public:
    void SetModel(const std::shared_ptr<SkinnedFbxModel>& model);
    void SetDefaultClip(const std::string& clipName);
    // モーションを再生する
    bool Play(const std::string& clipName, bool loop,
        float speed = 1.0f, bool restart = false);
    // 再生時間を進める
    void Update(float deltaTime);
    const SkinnedPose& GetPose() const 
    {
        return m_pose;
    }
    const std::string& GetCurrentClip() const 
    {
        return m_currentClip;
    }

private:
    // 再生するモデル・モーションデータ
    std::shared_ptr<SkinnedFbxModel> m_model;
    // 現在の各ボーンの姿勢
    SkinnedPose m_pose;
    // 現在再生しているモーション名
    std::string m_currentClip;
    // 待機など、戻り先のモーション名
    std::string m_defaultClip;
    // 現在の再生時間
    float m_time = 0.0f;
    // 再生速度
    float m_speed = 1.0f;
    // ループ再生するか
    bool m_loop = true;
};

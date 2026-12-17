#include "FbxObject.h"

#include "Engine/Graphics/ModelManager.h"

#include "Game/Animation/AnimationPresetLibrary.h"

#include <utility>
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

using namespace DirectX;
using namespace std;

// staticメンバの実体
XMFLOAT4X4 FbxObject::s_view = {};
XMFLOAT4X4 FbxObject::s_projection = {};

// スキニングモデルのキャッシュ。再生時間はこのキャッシュへ入れない
namespace
{
    shared_ptr<SkinnedFbxModel> LoadSkinnedShared(const string& file)
    {
        static unordered_map<string, weak_ptr<SkinnedFbxModel>> cache;
        const auto it = cache.find(file);
        if (it != cache.end())
        {
            auto existing = it->second.lock();
            if (existing) return existing;
        }

        auto model = make_shared<SkinnedFbxModel>();
        if (!model->Load(file)) return nullptr;

        cache[file] = model;

        return model;
    }
}

//========================================
// コンストラクタ
//========================================
FbxObject::FbxObject()
	: GameObject("FBX Model")
{
}

//========================================
// FBXファイルの設定
//========================================
bool FbxObject::SetModelPath(const string& filePath)
{
    // ファイルパスが空なら読み込まない
    if (filePath.empty())
    {
        return false;
    }

    //========================================
    // モデルに対応するアニメーション設定を探す
    //========================================

    const AnimationPresetLibrary::Preset* preset =
        AnimationPresetLibrary::Find(filePath);

    // 設定が存在する場合はボーン付きFBXを使用する
    const string resolvedPath =
        preset ? preset->modelPath : filePath;

    // 同じモデルが設定済みなら読み込み直さない
    if (m_modelPath == resolvedPath && m_model)
    {
        return true;
    }

    //========================================
    // モデルの読み込み
    //========================================

    shared_ptr<StaticFbxModel> pLoaded =
        ModelManager::GetInstance().Load(resolvedPath);

    // 読み込みに失敗した場合は以前のモデルを維持する
    if (!pLoaded)
    {
        return false;
    }

    // ボーン付きモデルの共有データ
    shared_ptr<SkinnedFbxModel> pAnimatedModel;

    //========================================
    // アニメーションの読み込み
    //========================================

    if (preset)
    {
        // ボーン・スキンウェイト付きモデルを読み込む
        pAnimatedModel = LoadSkinnedShared(resolvedPath);

        if (!pAnimatedModel) return false;

        // 登録されているモーションを順番に読み込む
        for (size_t i = 0; i < preset->clipCount; ++i)
        {
            const auto& clip = preset->clips[i];

            if (!pAnimatedModel->AddClip(
                clip.name,
                clip.path))
            {
                return false;
            }
        }

        // デフォルトモーションが登録されているか確認する
        if (!pAnimatedModel->HasClip(preset->defaultClip))
        {
            return false;
        }
    }

    //========================================
    // 読み込みに成功したモデルを反映する
    //========================================

    m_model = move(pLoaded);
    m_modelPath = resolvedPath;

    // ボーン付きモデルを保持する
    m_skinnedModel = move(pAnimatedModel);

    // 個別のアニメーターへモデルを設定する
    m_animator.SetModel(m_skinnedModel);

    // 以前のモーション登録情報を初期化する
    m_animationFiles.clear();
    m_defaultAnimation.clear();

    //========================================
    // デフォルトモーションの設定
    //========================================

    if (preset)
    {
        // JSON保存に使用するモーション情報を保持する
        for (size_t i = 0; i < preset->clipCount; ++i)
        {
            const auto& clip = preset->clips[i];

            m_animationFiles[clip.name] = clip.path;
        }

        // 初期モーションをループ再生する
        SetDefaultAnimation(preset->defaultClip);
    }

    return true;
}

//========================================
// ボーンアニメーションの設定
//========================================
bool FbxObject::AddAnimationClip(
    const string& name,
    const string& animationFbxPath)
{
    if (name.empty() ||
        animationFbxPath.empty() ||
        m_modelPath.empty())
    {
        return false;
    }
    // クリップが読み込めることを確認してから、
    // アニメーション描画に切り替える
    auto candidate = m_skinnedModel 
                     ? m_skinnedModel 
                     : LoadSkinnedShared(m_modelPath);
    if (!candidate) return false;
    if (!candidate->AddClip(name, animationFbxPath)) return false;
    if (!m_skinnedModel)
    {
        m_skinnedModel = candidate;
        m_animator.SetModel(candidate);
    }

    m_animationFiles[name] = animationFbxPath;
    if (m_defaultAnimation.empty())
    {
        SetDefaultAnimation(name);
    }
    return true;
}

void FbxObject::SetDefaultAnimation(const string& name)
{
    if (!m_skinnedModel || !m_skinnedModel->HasClip(name)) return;
    m_defaultAnimation = name;
    m_animator.SetDefaultClip(name);
    m_animator.Play(name, true, 1.0f, true);
}

bool FbxObject::PlayAnimation(
    const string& name,
    bool loop,
    float speed,
    bool restart)
{
    return m_animator.Play(name, loop, speed, restart);
}

void FbxObject::UpdateAnimation(float deltaTime)
{
    m_animator.Update(deltaTime);
}

//========================================
// ファイルパス取得
//========================================
const string& FbxObject::GetModelPath() const
{
	return m_modelPath;
}

//========================================
// カメラ行列設定
//========================================
void FbxObject::SetCameraMatrices(
	const XMFLOAT4X4& view, 
	const XMFLOAT4X4& projection)
{
	s_view = view;
	s_projection = projection;
}

//========================================
// 描画
//========================================
void FbxObject::Draw()
{
	if (!m_model) return;

	// Transformの物理座標は変更しない
    XMMATRIX world = GetRenderWorldMatrix();

	// シェーダーへ渡すために転置
	world = XMMatrixTranspose(world);

	XMFLOAT4X4 worldMatrix;
	XMStoreFloat4x4(&worldMatrix, world);

    // ボーンモデルならアニメーション対応の描画経路を使う
    if (m_skinnedModel)
    {
        m_skinnedModel->Draw(
            m_animator.GetPose(),
            worldMatrix,
            s_view,
            s_projection,
            GetColor()
        );
        return;
    }

	// StaticFbxModelで描画
	m_model->Draw(
		worldMatrix,
		s_view,
		s_projection,
		GetColor(),
		m_outlineEnabled,
		m_outlineColor
	);
}

void FbxObject::StartHitShake(float amplitude, float durationSeconds)
{
    // 無効な値では振動を開始しない
    if (amplitude <= 0.0f || durationSeconds <= 0.0f)
    {
        return;
    }

    m_hitShakeAmplitude = amplitude;
    m_hitShakeDuration = durationSeconds;
    m_hitShakeElapsed = 0.0f;
    m_hitShakeOffsetX = 0.0f;
    m_hitShakeOffsetZ = 0.0f;

    // スクワッシュ＆ストレッチは等倍から開始する
    // スクワッシュ＆ストレッチは等倍から開始する
    m_hitScaleHorizontal = 1.0f;
    m_hitScaleVertical = 1.0f;
    m_hitScalePivot = XMFLOAT3(0.0f, 0.0f, 0.0f);

    //========================================
    // 開始時に一回だけモデルの中心位置を決める
    //========================================
    XMFLOAT3 boundsMin = {};
    XMFLOAT3 boundsMax = {};
    bool hasBounds = false;

    if (m_skinnedModel)
    {
        // ボーン付きFBXは、現在の姿勢からモデルの範囲を取得する
        hasBounds = m_skinnedModel->GetAnimatedLocalBounds(
            m_animator.GetPose(), boundsMin, boundsMax
        );
    }
    else if (m_model && m_model->HasLocalBounds())
    {
        // 通常のFBXは、読み込み時に求めたローカルAABBを使う
        boundsMin = m_model->GetLocalBoundsMin();
        boundsMax = m_model->GetLocalBoundsMax();
        hasBounds = true;
    }

    if (hasBounds)
    {
        // AABBの中心を、描画だけの拡大縮小の基準点にする
        m_hitScalePivot = XMFLOAT3(
            (boundsMin.x + boundsMax.x) * 0.5f,
            (boundsMin.y + boundsMax.y) * 0.5f,
            (boundsMin.z + boundsMax.z) * 0.5f
        );
    }
}

void FbxObject::UpdateHitShake(float deltaTime)
{
    // 振動していない場合は描画位置を元へ戻す
    if (m_hitShakeDuration <= 0.0f) return;

    m_hitShakeElapsed += deltaTime;

    // 終了時はオフセットを必ずゼロに戻す
    if (m_hitShakeElapsed >= m_hitShakeDuration)
    {
        ResetHitShake();
        return;
    }

    // 時間が進むほど振動幅を小さくする
    const float progress = m_hitShakeElapsed / m_hitShakeDuration;
    const float remaining = 1.0f - progress;
    const float attenuation = remaining * remaining;

    //========================================
    // 被弾シェイク
    //========================================

    // 物理座標に触らず、描画用のX/Zオフセットだけを計算する
    // X方向とZ方向で周波数を変え、単調な往復を避ける
    constexpr float kHorizontalFrequency = 12.0f;
    constexpr float kDepthFrequency = 17.0f;
    constexpr float kDepthAmplitudeRatio = 0.40f;

    m_hitShakeOffsetX = sinf(
        XM_2PI * kHorizontalFrequency * m_hitShakeElapsed
    ) * m_hitShakeAmplitude * attenuation;
    m_hitShakeOffsetZ = sinf(
        XM_2PI * kDepthFrequency * m_hitShakeElapsed
    ) * m_hitShakeAmplitude * kDepthAmplitudeRatio * attenuation;

    //========================================
    // スクワッシュ＆ストレッチ
    //========================================

    // 各段階の終了位置
    constexpr float kSquashEnd = 0.30f;
    constexpr float kStretchEnd = 0.60f;

    // 潰れる：横・奥行きを広げて高さを低くする
    constexpr float kSquashHorizontal = 1.05f;
    constexpr float kSquashVertical = 0.92f;

    // 反動で伸びる：横・奥行きを細くして高さを伸ばす
    constexpr float kStretchHorizontal = 0.97f;
    constexpr float kStretchVertical = 1.06f;

    // 段階ごとの補間に使う変数
    float sectionTime = 0.0f;
    float smooth = 0.0f;

    if (progress < kSquashEnd)
    {
        //====================================
        // 等倍 → スクワッシュ
        //====================================
        sectionTime = progress / kSquashEnd;
        smooth = sectionTime * sectionTime *
            (3.0f - 2.0f * sectionTime);

        m_hitScaleHorizontal =
            1.0f + (kSquashHorizontal - 1.0f) * smooth;

        m_hitScaleVertical =
            1.0f + (kSquashVertical - 1.0f) * smooth;
    }
    else if (progress < kStretchEnd)
    {
        //====================================
        // スクワッシュ → ストレッチ
        //====================================
        sectionTime =
            (progress - kSquashEnd) /
            (kStretchEnd - kSquashEnd);

        smooth = sectionTime * sectionTime *
            (3.0f - 2.0f * sectionTime);

        m_hitScaleHorizontal =
            kSquashHorizontal +
            (kStretchHorizontal - kSquashHorizontal) * smooth;

        m_hitScaleVertical =
            kSquashVertical +
            (kStretchVertical - kSquashVertical) * smooth;
    }
    else
    {
        //====================================
        // ストレッチ → 等倍へ復帰
        //====================================
        sectionTime =
            (progress - kStretchEnd) /
            (1.0f - kStretchEnd);

        smooth = sectionTime * sectionTime *
            (3.0f - 2.0f * sectionTime);

        m_hitScaleHorizontal =
            kStretchHorizontal +
            (1.0f - kStretchHorizontal) * smooth;

        m_hitScaleVertical =
            kStretchVertical +
            (1.0f - kStretchVertical) * smooth;
    }
}


void FbxObject::ResetHitShake()
{
    m_hitShakeAmplitude = 0.0f;
    m_hitShakeDuration = 0.0f;
    m_hitShakeElapsed = 0.0f;
    m_hitShakeOffsetX = 0.0f;
    m_hitShakeOffsetZ = 0.0f;

    m_hitScaleHorizontal = 1.0f;
    m_hitScaleVertical = 1.0f;
    m_hitScalePivot = XMFLOAT3(0.0f, 0.0f, 0.0f);
}


void FbxObject::DrawSilhouetteMask() const
{
	if (!m_model) return;

    XMMATRIX world = GetRenderWorldMatrix();

	world = XMMatrixTranspose(world);
	
	XMFLOAT4X4 worldMatrix;
	XMStoreFloat4x4(&worldMatrix, world);

    if (m_skinnedModel)
    {
        m_skinnedModel->DrawMask(
            m_animator.GetPose(),
            worldMatrix,
            s_view,
            s_projection);
        return;
    }

	m_model->DrawSilhouetteMask(
		worldMatrix,
		s_view,
		s_projection
	);
}

//========================================
// 画面上で輪郭処理が必要な領域を計算する
//========================================
bool FbxObject::GetOutlineScreenRect(
    D3D11_RECT& result,
    UINT screenWidth,
    UINT screenHeight,
    int marginPixels) const
{
    // 画面サイズが不正なら処理しない
    if (screenWidth == 0 || screenHeight == 0)
    {
        return false;
    }

    // 静的モデルの場合のみ、
    // StaticFbxModelにAABBがあるか確認する
    if (!m_skinnedModel &&
        (!m_model || !m_model->HasLocalBounds()))
    {
        return false;
    }

    // カメラの手前にある頂点などを処理できない場合は、
    // 輪郭が欠けないよう安全に画面全体を使用する。
    const auto setFullScreen = [&]()
        {
            result.left = 0;
            result.top = 0;
            result.right = static_cast<LONG>(screenWidth);
            result.bottom = static_cast<LONG>(screenHeight);
        };

    // NOKOのカメラ行列は転置して保存されているため戻す。
    const XMMATRIX world = GetRenderWorldMatrix();
    const XMMATRIX view = XMMatrixTranspose(XMLoadFloat4x4(&s_view));
    const XMMATRIX projection = XMMatrixTranspose(XMLoadFloat4x4(&s_projection));
    const XMMATRIX worldViewProjection = world * view * projection;

    //========================================
    // 静的モデルとアニメーションモデルで
    // AABBの取得方法を切り替える
    //========================================

    // AABB
    XMFLOAT3 bmin = {};
    XMFLOAT3 bmax = {};

    if (m_skinnedModel)
    {
        //====================================
        // ボーンアニメーション付きFBX
        //====================================

        // 現在のボーン姿勢を取得
        const SkinnedPose& pose =
            m_animator.GetPose();

        // 現在の姿勢からモデル全体のAABBを計算
        if (!m_skinnedModel->GetAnimatedLocalBounds(
            pose,
            bmin,
            bmax))
        {
            // 計算不能な場合は安全側に倒す
            // 輪郭が欠けるより全画面描画を選ぶ
            setFullScreen();
            return true;
        }
    }
    else
    {
        //====================================
        // 通常の静的FBX
        //====================================

        // 従来の静的モデルAABBを使用
        bmin = m_model->GetLocalBoundsMin();
        bmax = m_model->GetLocalBoundsMax();
    }
    float minX =  (numeric_limits<float>::max)();
    float minY =  (numeric_limits<float>::max)();
    float maxX = -(numeric_limits<float>::max)();
    float maxY = -(numeric_limits<float>::max)();

    // AABBの8隅をスクリーン座標へ射影する。
    for (int i = 0; i < 8; ++i)
    {
        const float x = (i & 1) ? bmax.x : bmin.x;
        const float y = (i & 2) ? bmax.y : bmin.y;
        const float z = (i & 4) ? bmax.z : bmin.z;
        const XMVECTOR pos = XMVectorSet(x, y, z, 1.0f);
        const XMVECTOR clip = XMVector4Transform(pos, worldViewProjection);
        const float w = XMVectorGetW(clip);

        // 近クリップ面をまたぐ場合は射影AABBが不正確になるため全画面へ。
        const float clipZ = XMVectorGetZ(clip);
        if (w <= 0.0001f || clipZ < 0.0f || !isfinite(w))
        {
            setFullScreen();
            return true;
        }

        const float screenX = (XMVectorGetX(clip) / w * 0.5f + 0.5f) * screenWidth;
        const float screenY = (0.5f - XMVectorGetY(clip) / w * 0.5f) * screenHeight;
        if (!isfinite(screenX) || !isfinite(screenY))
        {
            setFullScreen();
            return true;
        }

        minX = (min)(minX, screenX);
        minY = (min)(minY, screenY);
        maxX = (max)(maxX, screenX);
        maxY = (max)(maxY, screenY);
    }

    // 影が画面外に出ないよう、輪郭線の太さと余白を足す。
    const float margin = static_cast<float>((max)(1, marginPixels) + 2);
    const float left = (max)(0.0f, (min)(float(screenWidth), floor(minX - margin)));
    const float top = (max)(0.0f, (min)(float(screenHeight), floor(minY - margin)));
    const float right = (max)(0.0f, (min)(float(screenWidth), ceil(maxX + margin)));
    const float bottom = (max)(0.0f, (min)(float(screenHeight), ceil(maxY + margin)));

    result.left = static_cast<LONG>(left);
    result.top = static_cast<LONG>(top);
    result.right = static_cast<LONG>(right);
    result.bottom = static_cast<LONG>(bottom);

    //========================================
    // アニメーションモデル用の暫定的な範囲拡張
    //========================================
    if (m_skinnedModel)
    {
        // 現在の矩形の大きさ
        const LONG rectWidth =
            result.right - result.left;

        const LONG rectHeight =
            result.bottom - result.top;

        // 元の矩形幅・高さの分だけ、
        // 4方向へ余裕を持たせる
        const LONG paddingX = rectWidth;
        const LONG paddingY = rectHeight;

        result.left = (max)(0L,result.left - paddingX);
        result.top = (max)(0L,result.top - paddingY);
        result.right = (min)(
            static_cast<LONG>(screenWidth),
            result.right + paddingX
            );
        result.bottom = (min)(
            static_cast<LONG>(screenHeight),
            result.bottom + paddingY
            );
    }

    // 完全に画面外なら合成描画自体を省略できる。
    return result.left < result.right && result.top < result.bottom;
}

XMMATRIX FbxObject::GetRenderWorldMatrix() const
{
    // 既存のTransformは変更しない
    const XMMATRIX baseWorld = GetTransform().GetWorldMatrix();

    // 演出がない場合は従来の行列を使用する
    if (m_hitShakeDuration <= 0.0f)
    {
        return baseWorld;
    }

    //========================================
    // モデルの中心を基準に拡大縮小する
    //========================================

     // ローカル中心を原点へ移動する
    const XMMATRIX toOrigin = XMMatrixTranslation(
        -m_hitScalePivot.x,
        -m_hitScalePivot.y,
        -m_hitScalePivot.z
    );

    // 横・奥行きと高さを別々の倍率で変形する
    const XMMATRIX scale = XMMatrixScaling(
        m_hitScaleHorizontal,
        m_hitScaleVertical,
        m_hitScaleHorizontal
    );

    // 原点から元の中心位置へ戻す
    const XMMATRIX fromOrigin = XMMatrixTranslation(
        m_hitScalePivot.x,
        m_hitScalePivot.y,
        m_hitScalePivot.z
    );

    // 既存の被弾シェイクによる平行移動
    const XMMATRIX shake = XMMatrixTranslation(
        m_hitShakeOffsetX,
        0.0f,
        m_hitShakeOffsetZ
    );

    // 物理Transformを変更しない描画専用World行列
    return toOrigin * scale * fromOrigin * baseWorld * shake;
}

//========================================
// 複製
//========================================
unique_ptr<GameObject> FbxObject::Clone() const
{
	unique_ptr<FbxObject> pCopy(new FbxObject());

	// モデルを再読み込みせず共有
	pCopy->m_modelPath = m_modelPath;
	pCopy->m_model = m_model;
    // 輪郭線の設定をコピー
	pCopy->m_outlineEnabled = m_outlineEnabled;
	pCopy->m_outlineColor = m_outlineColor;
	pCopy->m_outlineWidth = m_outlineWidth;
    // アニメーション情報をコピー
    pCopy->m_skinnedModel = m_skinnedModel;
    pCopy->m_animator = m_animator;
    pCopy->m_animationFiles = m_animationFiles;
    pCopy->m_defaultAnimation = m_defaultAnimation;

	// 名前・Transform・色・Componentをコピー
	CopyCommonStateTo(*pCopy);

	return pCopy;
}
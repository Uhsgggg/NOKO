#pragma once

#include "Engine/Scene/Component.h"

// 生成地点の種類
enum class SpawnPointType
{
	Enemy = 0,
	Gimmick = 1,
};

class SpawnPointComponent : public Component
{
public:
    explicit SpawnPointComponent(GameObject* pOwner);
    const char* GetTypeId() const override
    {
        return "SpawnPoint";
    }
    const char* GetTypeName() const override
    {
        return "生成地点";
    }

    std::unique_ptr<Component> Clone(GameObject* pNewOwner) const override;
    
    // 生成する種類を取得する
    SpawnPointType GetSpawnType() const
    {
        return m_spawnType;
    }
    // 生成する種類を設定する。
    void SetSpawnType(SpawnPointType type)
    {
        m_spawnType = type;
    }

#ifdef _DEBUG
    void DrawDebugInspector() override;
#endif

private:

    SpawnPointType m_spawnType = SpawnPointType::Enemy;
};


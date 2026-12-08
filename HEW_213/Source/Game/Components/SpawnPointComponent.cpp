#include "SpawnPointComponent.h"

#ifdef _DEBUG
#include "imgui.h"
#endif

using namespace std;

SpawnPointComponent::SpawnPointComponent(GameObject* pOwner)
    : Component(pOwner)
{
}

unique_ptr<Component> SpawnPointComponent::Clone(
    GameObject* pNewOwner) const
{
    auto pCopy = make_unique<SpawnPointComponent>(pNewOwner);

    pCopy->SetSpawnType(m_spawnType);
    pCopy->SetEnabled(IsEnabled());

    return pCopy;
}

#ifdef _DEBUG

void SpawnPointComponent::DrawDebugInspector()
{
    int type = static_cast<int>(m_spawnType);

    const char* types[] =
    {
        "雑魚敵",
        "爆発ギミック"
    };

    if (ImGui::Combo("生成する種類", &type, types, 2))
    {
        SetSpawnType(static_cast<SpawnPointType>(type));
    }

    ImGui::TextUnformatted(
        "Play中は非表示。Transformの位置を使用します。");
}

#endif
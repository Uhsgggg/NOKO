#pragma once

#include <d3d11.h>

class FbxObject;

// シルエットアウトラインを管理する機能
//  - classじゃなくてnamespaceにする理由
//    輪郭描画機能を1つだけ用意して、複数のFBXから共有するため、
//    各FBXが輪郭描画用の巨大なクラスを所有する必要がない。
namespace SilhouetteOutlineRenderer
{
	bool Initialize();
	void Shutdown();
	bool Resize(UINT width, UINT height);
	void Draw(const FbxObject& object);
}
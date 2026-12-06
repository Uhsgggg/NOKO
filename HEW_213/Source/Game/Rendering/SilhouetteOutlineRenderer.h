#pragma once

#include <d3d11.h>
#include <vector>

class FbxObject;

// シルエットアウトラインを管理する機能
//  - classじゃなくてnamespaceにする理由
//    輪郭描画機能を1つだけ用意して、複数のFBXから共有するため、
//    各FBXが輪郭描画用の巨大なクラスを所有する必要がない。
namespace SilhouetteOutlineRenderer
{
	// アウトライン処理の実行回数を確認するための情報
	struct Statistics
	{
		unsigned int submittedObjects = 0;
		unsigned int visibleObjects = 0;
		unsigned int maskClears = 0;
		unsigned int compositeDraws = 0;
		unsigned int drawnTiles = 0;
	};

	// GPUリソースの初期化
	bool Initialize();
	// GPUリソースの解放
	void Shutdown();
	// 画面サイズが変更されたときに呼び出す
	bool Resize(UINT width, UINT height);
	// 複数FBXの輪郭をまとめて描画する
	void DrawBatch(const std::vector<const FbxObject*>& objects);
	// 従来コードとの互換用
	void Draw(const FbxObject& object);
	// 前回の輪郭処理の統計を取得する
	Statistics GetLastStatistics();
}
#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>

// モデルごとのアニメーション設定を一元管理すする
namespace AnimationPresetLibrary
{
	// モーション名とファイルパスの対応
	struct Clip
	{
		const char* name;
		const char* path;
	};

	// モデルに適用するアニメーション設定
	struct Preset
	{
		// 描画に使用するボーン付きFBX
		const char* modelPath;
		// 初期状態で再生するモーション名
		const char* defaultClip;
		// 登録するモーションの一覧
		const Clip* clips;
		// モーションの登録数
		std::size_t clipCount;
	};

	// パスの大文字・小文字と区切り文字を統一する
	inline std::string NormalizePath(std::string path)
	{
		// バックスラッシュをスラッシュに統一する
		std::replace(path.begin(), path.end(), '\\', '/');
		// アルファベットを小文字に変換する
		std::transform(path.begin(), path.end(),
			path.begin(),
			[](unsigned char c)
			{
				return static_cast<char>(std::tolower(c));
			}
		);

		return path;
	}

	// モデルのパスに対応する設定を取得する
	inline const Preset* Find(const std::string& requestedPath)
	{
		//========================================
		// 雑魚敵のモーション一覧
		//========================================
		static const Clip enemyClips[] =
		{
			{ "Idle", "Assets/Model/Enemy_Idle.fbx" }
		};

		//========================================
		// ボスのモーション一覧
		//========================================
		static const Clip bossClips[] =
		{
			{ "Idle", "Assets/Model/Boss_Idle.fbx" }
		};

		//========================================
		// エネミーの設定
		//========================================
		static const Preset enemyPreset =
		{
			"Assets/Model/Enemy_Idle.fbx",
			"Idle",
			enemyClips,
			sizeof(enemyClips) / sizeof(enemyClips[0])
		};

		//========================================
		// ボスの設定
		//========================================
		static const Preset bossPreset =
		{
			"Assets/Model/Boss_Idle.fbx",
			"Idle",
			bossClips,
			sizeof(bossClips) / sizeof(bossClips[0])
		};

		// 入力されたパスを比較用に変換する
		const std::string path = NormalizePath(requestedPath);

		// 古いモデルも新しいボーン付きモデルに対応させる
		if (path == "assets/model/enemy_idle.fbx")
		{
			return &enemyPreset;
		}

		// ボスのモデルを判定する
		if (path == "assets/model/boss_idle.fbx")
		{
			return &bossPreset;
		}

		// 登録されていないモデルには自動設定を適用しない
		return nullptr;
	}
}
#include "DamageFormula.h"
#include <cmath>
#include <climits>

using namespace std;

int DamageFormula::Calculate(
		float baseDamage,
		float reflectionMultiplier,
		int reflectionCount)
{
	// 異常な値ならダメージを与えない
	if (!isfinite(baseDamage) || !isfinite(reflectionMultiplier))
	{
		return 0;
	}
	// ダメージがマイナスなら 0 を返す
	if (baseDamage <= 0 || reflectionMultiplier < 0)
	{
		return 0;
	}
	// 反射回数がマイナスにならないようにする
	if (reflectionCount < 0)
	{
		reflectionCount = 0;
	}

	// 初期状態からのダメージ増加量
	float additionalDamage = 
		baseDamage * 
		(pow(reflectionMultiplier, reflectionCount - 1) - 1.0f);
	// 基礎ダメージに増加量を加算する
	float calculateDamage = baseDamage + additionalDamage;
	// 最大ダメージが2,147,483,647ダメージを超えないようにする
	if (static_cast<double>(calculateDamage) >= INT_MAX)
	{
		return INT_MAX;
	}
	return static_cast<int>(calculateDamage);
}

float DamageFormula::GetAttackMultiplier(float baseDamage, float reflectionMultiplier, int attackLevel)
{
	//attackLevelの初期値
	constexpr int kInitialAttackLevel = 1;

	//初期ダメージを計算
	const int initialDamage = Calculate(baseDamage, reflectionMultiplier, kInitialAttackLevel);

	//基準が０の場合は倍率を定義出来ないため、０を返す
	if (initialDamage <= 0)
	{
		return 0.0f;
	}

	//現在のダメージ計算
	const int currentDamage = Calculate(baseDamage, reflectionMultiplier, attackLevel);

	//整数同士の除算では少数部分が失われるのでfloatへ変換する
	return static_cast<float>(currentDamage) / static_cast<float>(initialDamage);
}

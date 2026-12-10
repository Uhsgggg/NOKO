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
#pragma once

class DamageFormula
{
public:
	static int Calculate(
		float baseDamage,
		float bonusRatePerReflection,
		int reflectionCount);

	// 初期ダメージを1倍としたときの現在の攻撃倍率を取得する。
	// 初期ダメージが0以下の場合は0を返す。
	static float GetAttackMultiplier(
		float baseDamage,
		float reflectionMultiplier,
		int attackLevel);
};
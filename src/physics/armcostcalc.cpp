#include "physics/armcostcalc.h"

// 調整用の値（はじめの減る量。-1 はその腕にない欄）
// 刀の強攻撃は、飛んだ瞬間に「強・外れ」を減らし、当たったら「強・当たり − 強・外れ」を足す。
// 外れ（空振り）は、前の値の 4 割（60% 減らした。2026-12-07）。
// ハンマー・ナックルは耐久を 2 倍にした扱いで、弱当たり・そのほかを半分にする。強当たりと外れは前の値のまま（2 倍の耐久から 2 倍減る）。
static constexpr int DEFAULT_COSTS[ARM_COST_ROW_COUNT][ARM_COST_ITEM_COUNT] = {
	//  弱当たり 弱外れ 強当たり 強外れ そのほか
	{ 34,  6, 50, 10, -1 }, // 触手（弱：つかんだ・足場に付いた）
	{ 25, 25, 50, 30, 25 }, // ハンマー（強：衝撃波、そのほか：空中の跳ね）
	{ 17, 15, 50, 25, -1 }, // ナックル（強：突進。空中の突進も地上と同じ）
	{ 17, 17, -1, -1, -1 }, // レーザー（弱：単発。当たり・外れとも6発で使い切る。強の砲は撃つと残りを全部使うので表にない。2026-12-11）
	{ 34,  6, 50, 16, -1 }, // 刀（強：飛んで当たった・当たらない）
	{ 34,  6, 50, 10, -1 }, // モーニングスター（弱：扇、強：投げた鉄球の行きか帰りが当たった・戻るまで当たらない。回している間は減らない）
	{ 24,  6, 50, 12, -1 }, // 槍（弱：地上3段の後も残り耐久で空中追撃できる。強：急降下）
	{ -1, -1, -1, -1, -1 }, // ミサイル（1発ごとに16を持ちで割って減らし、6発目の腕で使い切る。表では変えない）
};

ARM_COST_TABLE ArmCostCalcDefault()
{
	ARM_COST_TABLE table{};
	for (int row = 0; row < ARM_COST_ROW_COUNT; ++row) {
		for (int item = 0; item < ARM_COST_ITEM_COUNT; ++item) {
			table.Values[row][item] = DEFAULT_COSTS[row][item] < 0 ? 0 : DEFAULT_COSTS[row][item];
		}
	}
	return table;
}

bool ArmCostCalcIsUsed(int row, int item)
{
	if (row < 0 || row >= ARM_COST_ROW_COUNT || item < 0 || item >= ARM_COST_ITEM_COUNT) return false;
	return DEFAULT_COSTS[row][item] >= 0;
}

void ArmCostCalcSet(ARM_COST_TABLE& table, int row, int item, int value)
{
	if (!ArmCostCalcIsUsed(row, item)) return;
	table.Values[row][item] = value < 0 ? 0 : (value > ARM_COST_MAX ? ARM_COST_MAX : value);
}

int ArmCostCalcUsedCount()
{
	int count = 0;
	for (int row = 0; row < ARM_COST_ROW_COUNT; ++row) {
		for (int item = 0; item < ARM_COST_ITEM_COUNT; ++item) if (ArmCostCalcIsUsed(row, item)) ++count;
	}
	return count;
}

bool ArmCostCalcUsedCell(int index, int& row, int& item)
{
	for (int r = 0; r < ARM_COST_ROW_COUNT; ++r) {
		for (int i = 0; i < ARM_COST_ITEM_COUNT; ++i) {
			if (!ArmCostCalcIsUsed(r, i)) continue;
			if (index-- == 0) { row = r; item = i; return true; }
		}
	}
	return false;
}

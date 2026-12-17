#include "gtest/gtest.h"
#include "physics/podiumcalc.h"

// 一人なら中央。全員同点なら全員が同じ高さの金の台に立つ。
TEST(PodiumCalcTest, SoloAndSharedFirst)
{
	VersusCalc v;
	v.Reset();
	v.SetSlotDevice(0, 0);
	EXPECT_NEAR(0.0f, PodiumCalc(v, 0).Places[0].X, 0.001f);
	for (int i = 1; i < 4; ++i) v.SetSlotDevice(i, i);
	const PodiumCalc p(v, 100);
	EXPECT_EQ(4, p.Count);
	EXPECT_EQ(1, p.Places[3].Rank);
	EXPECT_EQ(p.Places[0].Height, p.Places[3].Height);
	EXPECT_NEAR(0.0f, p.Angle, 0.001f);
}

// 3P が優勝、1P が準優勝、2P と 4P が同率3位。単独4位は台に出さない。
TEST(PodiumCalcTest, RankedSlotsAndSharedThird)
{
	VersusCalc v;
	v.Reset();
	for (int i = 0; i < 4; ++i) v.SetSlotDevice(i, i);
	for (int slot : { 2, 2, 0 }) {
		v.RecordAttack(slot, 3);
		v.RecordOut(3);
	}
	const PodiumCalc p(v, 0);
	EXPECT_EQ(4, p.Count);
	EXPECT_EQ(0, p.Places[0].Slot);
	EXPECT_EQ(2, p.Places[1].Slot);
	EXPECT_EQ(3, p.Places[2].Rank);
	EXPECT_EQ(3, p.Places[3].Rank);
	v.RecordAttack(1, 3);
	v.RecordOut(3);
	EXPECT_EQ(3, PodiumCalc(v, 0).Count);
}

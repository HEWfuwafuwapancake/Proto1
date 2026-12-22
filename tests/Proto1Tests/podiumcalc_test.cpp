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

// CPUもリザルトと同じ順位で表彰し、ダミーは出さない。
TEST(PodiumCalcTest, CpuWinnerAndHumanRunnerUp)
{
	VersusCalc v;
	v.Reset();
	v.SetSlotDevice(0, 0);
	v.SetSlotDevice(2, VERSUS_DEVICE_CPU);
	v.RecordAttack(2, 0);
	v.RecordOut(0);
	const PodiumCalc p(v, 60);
	EXPECT_EQ(2, p.Count);
	EXPECT_EQ(2, p.Places[0].Slot);
	EXPECT_EQ(1, p.Places[0].Rank);
	EXPECT_TRUE(p.Progress > 0 && p.Progress < 1);
	EXPECT_TRUE(p.Distance > 0);
	EXPECT_TRUE(p.Impact > 0);
	EXPECT_EQ(0.0f, p.Overlay);
	const PodiumCalc result(v, PodiumCalc::FRAMES + PodiumCalc::SLIDE_FRAMES);
	EXPECT_EQ(1.0f, result.Overlay);
	EXPECT_EQ(1.0f, result.Progress);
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

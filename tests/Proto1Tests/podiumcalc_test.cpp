#include "gtest/gtest.h"
#include "physics/podiumcalc.h"

// 1人の勝者は 着地 → 腕 → 顔 → 決めポーズ の順に映し、一覧では画面の右へ寄る。
TEST(PodiumCalcTest, SingleWinnerCutsAndMovesAside)
{
	VersusCalc v;
	v.Reset();
	v.SetSlotDevice(0, 0);
	v.SetSlotDevice(2, VERSUS_DEVICE_CPU);
	v.RecordAttack(2, 0);
	v.RecordOut(0);
	const PodiumCalc start(v, 0);
	EXPECT_EQ(1, start.WinnerCount);
	EXPECT_EQ(2, start.Winners[0].Slot);
	EXPECT_EQ(1, start.LoserCount);
	EXPECT_EQ(0, start.Losers[0].Slot);
	EXPECT_EQ(2, start.Losers[0].Rank);
	EXPECT_NEAR(1.0f, start.Fall, 0.001f);
	EXPECT_EQ(PODIUM_CUT_LAND, start.Cut);
	const PodiumCalc land(v, PodiumCalc::LAND_FRAME);
	EXPECT_NEAR(0.0f, land.Fall, 0.001f);
	EXPECT_NEAR(1.0f, land.Shake, 0.001f);
	EXPECT_EQ(PODIUM_CUT_ARM, PodiumCalc(v, PodiumCalc::ARM_FRAME).Cut);
	EXPECT_EQ(PODIUM_CUT_FACE, PodiumCalc(v, PodiumCalc::FACE_FRAME).Cut);
	const PodiumCalc text(v, PodiumCalc::TEXT_FRAME);
	EXPECT_EQ(PODIUM_CUT_POSE, text.Cut);
	EXPECT_NEAR(1.0f, text.Text, 0.001f);
	EXPECT_NEAR(0.0f, text.Winners[0].Screen, 0.001f);
	const PodiumCalc list(v, PodiumCalc::FRAMES);
	EXPECT_TRUE(list.Winners[0].Screen > 0.1f);
	EXPECT_NEAR(1.0f, list.Pose, 0.001f);
	EXPECT_NEAR(0.0f, list.Overlay, 0.001f);
	EXPECT_NEAR(1.0f, PodiumCalc(v, PodiumCalc::FRAMES + PodiumCalc::SLIDE_FRAMES).Overlay, 0.001f);
}

// 引き分けは寄りを挟まず、全員を左から等間隔に並べて同時に見せる。
TEST(PodiumCalcTest, TieShowsEveryWinnerSideBySide)
{
	VersusCalc v;
	v.Reset();
	for (int i = 0; i < 4; ++i) v.SetSlotDevice(i, i);
	const PodiumCalc p(v, PodiumCalc::ARM_FRAME);
	EXPECT_EQ(4, p.WinnerCount);
	EXPECT_EQ(0, p.LoserCount);
	EXPECT_EQ(PODIUM_CUT_LAND, p.Cut);
	EXPECT_NEAR(-0.75f, p.Winners[0].Screen, 0.001f);
	EXPECT_NEAR(0.75f, p.Winners[3].Screen, 0.001f);
}

// 順位の行は上から順に入り、メニューが出る前に4人分が入り終わる。
TEST(PodiumCalcTest, RowsEnterInOrderBeforeMenu)
{
	EXPECT_NEAR(0.0f, PodiumCalc::CalcRow(PodiumCalc::LIST_FRAME, 0), 0.001f);
	const int frame = PodiumCalc::LIST_FRAME + PodiumCalc::ROW_GAP;
	EXPECT_TRUE(PodiumCalc::CalcRow(frame, 0) > PodiumCalc::CalcRow(frame, 1));
	EXPECT_NEAR(1.0f, PodiumCalc::CalcRow(PodiumCalc::FRAMES, FIGHTER_COUNT - 1), 0.001f);
}

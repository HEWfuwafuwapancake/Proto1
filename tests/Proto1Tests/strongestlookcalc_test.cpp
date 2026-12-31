#include "physics/strongestlookcalc.h"
#include <gtest/gtest.h>

// 撃つ瞬間は輪の面、終点では狙った長さ、閉じ始めるまでに輪の奥へ戻る。
TEST(StrongestLookCalcTest, TapFistFollowsHitPathAndReturns)
{
	EXPECT_LT(StrongestLookTapExtend(5.4f, 5.0f), -1.0f);
	EXPECT_NEAR(StrongestLookTapExtend(9.0f, 5.0f), 0.0f, 0.001f);
	EXPECT_NEAR(StrongestLookTapExtend(13.5f, 5.0f), 2.5f, 0.001f);
	EXPECT_NEAR(StrongestLookTapExtend(18.0f, 5.0f), 5.0f, 0.001f);
	EXPECT_LT(StrongestLookTapExtend(STRONGEST_TAP_CLOSE_FRAME, 5.0f), -1.0f);
}

// 装甲は輪を通る間は閉じ、出てから開く。
TEST(StrongestLookCalcTest, ArmourOpensAfterRing)
{
	EXPECT_NEAR(StrongestLookArmourFrame(0.5f), StrongestLookArmourFrame(0.0f), 0.001f);
	EXPECT_NEAR(StrongestLookArmourFrame(3.0f), 20.0f, 0.001f);
}

// 膜の穴は、腕が通っている間だけ開く。
TEST(StrongestLookCalcTest, HoleOpensOnlyForArm)
{
	EXPECT_FLOAT_EQ(StrongestLookHole(-20.0f), 0.0f);
	EXPECT_GT(StrongestLookHole(0.0f), 12.0f);
	EXPECT_NEAR(StrongestLookHole(80.0f), 8.2f, 0.001f);
}

// 構えは導入を1回だけ見せて、あとは同じ所をくり返す。
TEST(StrongestLookCalcTest, ChargeLoopsAfterIntro)
{
	EXPECT_NEAR(StrongestLookChargeTime(0.06f), 0.06f, 0.0001f);
	EXPECT_NEAR(StrongestLookChargeTime(0.12f + 0.6f + 0.25f), 0.37f, 0.0001f);
}

// 短い跳躍でも長い跳躍でも、着地の瞬間に叩きつけた姿勢になる。
TEST(StrongestLookCalcTest, SlamLandsOnHitFrame)
{
	for (const float landing : { 0.2f, 0.9f }) {
		EXPECT_NEAR(StrongestLookLeapFrame(landing, landing), STRONGEST_SLAM_HIT_FRAME, 0.001f);
		EXPECT_NEAR(StrongestLookSwing(landing, landing), 1.0f, 0.001f);
		EXPECT_NEAR(StrongestLookSwing(landing - 0.12f, landing), 0.0f, 0.001f);
	}
	// 着地しないなら、振り上げたまま待つ。
	EXPECT_NEAR(StrongestLookLeapFrame(2.0f, -1.0f), 22.8f, 0.001f);
	EXPECT_FLOAT_EQ(StrongestLookSwing(2.0f, -1.0f), 0.0f);
}

// 着地後は、拳がほどけてから輪が閉じ、硬直が終わる前に全部消える。
TEST(StrongestLookCalcTest, SlamClearsBeforeRecoveryEnds)
{
	EXPECT_FLOAT_EQ(StrongestLookDissolve(0.1f), 0.0f);
	EXPECT_NEAR(StrongestLookDissolve(1.1f), 1.0f, 0.001f);
	EXPECT_LT(StrongestLookSlamPortalFrame(true, 1.0f), STRONGEST_TAP_CLOSE_FRAME);
	EXPECT_NEAR(StrongestLookSlamPortalFrame(true, 1.4f), STRONGEST_TAP_LAST_FRAME, 0.001f);
}

// 当てた装甲は一度沈んで戻る。当てていなければ動かない。
TEST(StrongestLookCalcTest, RecoilSinksOnce)
{
	EXPECT_FLOAT_EQ(StrongestLookRecoil(-1.0f, 0.1f), 0.0f);
	EXPECT_NEAR(StrongestLookRecoil(0.035f, 0.1f), 1.0f, 0.01f);
	EXPECT_FLOAT_EQ(StrongestLookRecoil(0.1f, 0.1f), 0.0f);
}

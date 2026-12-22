#include <gtest/gtest.h>
#include "physics/toycalc.h"

// 被弾の三角は胸の両側に広がって消える。
TEST(ToyCalcTest, DamageSpreadsThenDisappears)
{
	const TOY_POSE right = ToyCalcPose(TOY_DAMAGE, 0, 0.3f);
	EXPECT_GT(right.X, ToyCalcPose(TOY_DAMAGE, 0, 0.05f).X);
	EXPECT_LT(ToyCalcPose(TOY_DAMAGE, 3, 0.3f).X, 0.0f);
	EXPECT_GT(right.Alpha, 0.0f);
	EXPECT_EQ(ToyCalcPose(TOY_DAMAGE, 0, ToyCalcLife(TOY_DAMAGE)).Alpha, 0.0f);
}

// 大きな×は場外位置に残り、小さな×だけが飛び散る。
TEST(ToyCalcTest, RingOutKeepsLargeCrossAtCenter)
{
	const TOY_POSE center = ToyCalcPose(TOY_OUT, 0, 0.5f);
	const TOY_POSE outer = ToyCalcPose(TOY_OUT, 1, 0.5f);
	EXPECT_EQ(center.X, 0.0f);
	EXPECT_EQ(center.Y, 0.0f);
	EXPECT_GT(outer.X, center.Size * 0.5f);
	EXPECT_GT(center.Size, outer.Size);
}

// 腕の破片は上がったあと落ちる。
TEST(ToyCalcTest, BrokenArmPiecesFall)
{
	const float high = ToyCalcPose(TOY_BREAK, 2, 0.4f).Y;
	EXPECT_GT(high, 0.0f);
	EXPECT_LT(ToyCalcPose(TOY_BREAK, 2, 0.9f).Y, high);
}

// 得点の星は中央の上に左右対称の扇を作る。
TEST(ToyCalcTest, ScoreFansAboveWinner)
{
	const TOY_POSE left = ToyCalcPose(TOY_SCORE, ToyCalcCount(TOY_SCORE) - 1, 0.5f);
	EXPECT_LT(left.X, 0.0f);
	EXPECT_NEAR(left.X, -ToyCalcPose(TOY_SCORE, 1, 0.5f).X, 0.001f);
	EXPECT_GT(ToyCalcPose(TOY_SCORE, 3, 0.5f).Y, ToyCalcPose(TOY_SCORE, 0, 0.5f).Y);
}

// 土ぼこりの□は、横より上へ大きく動き、透けずにはっきり出たまま、短い時間で消える。
TEST(ToyCalcTest, DustRisesThenVanishes)
{
	const TOY_POSE start = ToyCalcPose(TOY_DUST, 0, 0.0f);
	const TOY_POSE later = ToyCalcPose(TOY_DUST, 0, ToyCalcLife(TOY_DUST) * 0.5f);
	EXPECT_GT(later.Y - start.Y, (later.X - start.X) * 5.0f);
	EXPECT_EQ(later.Alpha, 1.0f);
	EXPECT_LT(ToyCalcLife(TOY_DUST), ToyCalcLife(TOY_DAMAGE));
	EXPECT_EQ(ToyCalcPose(TOY_DUST, 0, ToyCalcLife(TOY_DUST)).Alpha, 0.0f);
}

// 円周の□は、単押しの□の2倍の数が、水平な円の上に等しい間隔で並ぶ。
TEST(ToyCalcTest, DustRingStandsOnCircle)
{
	const int count = ToyCalcCount(TOY_DUST_RING);
	EXPECT_EQ(count, ToyCalcCount(TOY_DUST) * 2);
	EXPECT_LE(count, TOY_MAX_PIECES);
	const VEC3 first = ToyCalcOffset(TOY_DUST_RING, 0);
	const VEC3 opposite = ToyCalcOffset(TOY_DUST_RING, count / 2);
	EXPECT_NEAR(first.X, TOY_DUST_RING_RADIUS, 0.001f);
	EXPECT_NEAR(opposite.X, -TOY_DUST_RING_RADIUS, 0.001f);
	EXPECT_EQ(first.Y, 0.0f);
}

// physics/strongestcalc.h（最強アーム）の単体テスト
#include <gtest/gtest.h>
#include "physics/strongestcalc.h"

static constexpr float EPSILON = 0.0001f;
static constexpr float PI = 3.14159265f;

// 立っている体（足元 x, z、高さ 1.8m、半径 0.4m）。
static CAPSULE MakeBody(float x, float y, float z)
{
	return { { x, y + 0.4f, z }, { x, y + 1.4f, z }, 0.4f };
}

// +Z へ 15m 進む、幅4m・高さ10m の通り道。
static STRONGEST_FIST_PATH MakePath()
{
	return { { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 15.0f }, 2.0f, 5.0f };
}

// 拳が終点まで来たら、通り道の中の相手（横 2m 以内）に当たり、外の相手には当たらない。
TEST(StrongestCalcTest, FistPathHitsInsideWidth)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_TRUE(StrongestCalcInFistPath(path, 1.0f, MakeBody(0.0f, 0.0f, 10.0f)));
	EXPECT_TRUE(StrongestCalcInFistPath(path, 1.0f, MakeBody(2.2f, 0.0f, 10.0f))); // 体の太さの分は広く見る
	EXPECT_FALSE(StrongestCalcInFistPath(path, 1.0f, MakeBody(3.0f, 0.0f, 10.0f)));
	EXPECT_FALSE(StrongestCalcInFistPath(path, 1.0f, MakeBody(0.0f, 0.0f, 17.0f))); // 終点より先
}

// 高さは線から上下 5m ずつ。高台の上（4m 上）には当たり、8m 上には当たらない。
TEST(StrongestCalcTest, FistPathHasTenMeterHeight)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_TRUE(StrongestCalcInFistPath(path, 1.0f, MakeBody(0.0f, 4.0f, 8.0f)));
	EXPECT_FALSE(StrongestCalcInFistPath(path, 1.0f, MakeBody(0.0f, 8.0f, 8.0f)));
}

// 拳の先がまだ来ていない所の相手には、まだ当たらない。
TEST(StrongestCalcTest, FistPathGrowsWithReach)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_FALSE(StrongestCalcInFistPath(path, 0.3f, MakeBody(0.0f, 0.0f, 10.0f)));
	EXPECT_TRUE(StrongestCalcInFistPath(path, 0.7f, MakeBody(0.0f, 0.0f, 10.0f)));
}

// 入力の向きへ曲がるが、始めの向きから左右 20° までに止まる。
TEST(StrongestCalcTest, SteerIsLimitedToMaxAngle)
{
	const float maxAngle = 20.0f * PI / 180.0f;
	const VEC3 base{ 0.0f, 0.0f, 1.0f };
	const VEC3 small = StrongestCalcSteer(base, { sinf(0.1f), 0.0f, cosf(0.1f) }, maxAngle);
	EXPECT_NEAR(atan2f(small.X, small.Z), 0.1f, EPSILON);
	const VEC3 right = StrongestCalcSteer(base, { 1.0f, 0.0f, 0.0f }, maxAngle);
	EXPECT_NEAR(atan2f(right.X, right.Z), maxAngle, EPSILON);
	const VEC3 none = StrongestCalcSteer(base, { 0.0f, 0.0f, 0.0f }, maxAngle);
	EXPECT_NEAR(none.Z, 1.0f, EPSILON);
}

// 60fps で進めると 0.18・0.36・0.54 秒に衝撃が出て、1秒進めても3回までで止まる。
TEST(StrongestCalcTest, ShocksFireThreeTimesAtSixtyFps)
{
	const float dt = 1.0f / 60.0f;
	float time = 0.0f;
	int total = 0;
	int firstFrame = -1;
	for (int frame = 0; frame < 60; ++frame) {
		const float before = time;
		time += dt;
		const int shocks = StrongestCalcCountShocks(before, time, 0.18f, 3);
		if (shocks > 0 && firstFrame < 0) firstFrame = frame;
		total += shocks;
	}
	EXPECT_EQ(total, 3);
	EXPECT_EQ(firstFrame, 10); // 11フレーム目（0.183 秒）に1回目
}

// 残り30秒になった瞬間に、浮島の中央に1回だけ出る。拾ったらもう出ない。
TEST(StrongestCalcTest, CapsuleSpawnsOnceAtThirtySeconds)
{
	STAGE stage{ 2.0f, -3.0f, 15.0f, 15.0f, 1.0f, 2.0f, -15.0f };
	StrongestCapsuleCalc calc;
	calc.Reset();
	EXPECT_FALSE(calc.Step(stage, 31));
	EXPECT_FALSE(calc.IsActive());
	EXPECT_TRUE(calc.Step(stage, 30));
	EXPECT_TRUE(calc.IsActive());
	EXPECT_NEAR(calc.GetPosition().X, 2.0f, EPSILON);
	EXPECT_NEAR(calc.GetPosition().Y, 1.0f, EPSILON);
	EXPECT_NEAR(calc.GetPosition().Z, -3.0f, EPSILON);
	EXPECT_TRUE(calc.IsTouching(MakeBody(2.0f, 1.0f, -3.0f)));
	EXPECT_FALSE(calc.IsTouching(MakeBody(6.0f, 1.0f, -3.0f)));
	calc.Take();
	EXPECT_FALSE(calc.IsActive());
	EXPECT_FALSE(calc.Step(stage, 10));
	EXPECT_FALSE(calc.IsActive());
}

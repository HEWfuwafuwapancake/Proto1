// physics/strongestcalc.h（最強アーム）の単体テスト
#include <gtest/gtest.h>
#include "physics/strongestcalc.h"

static constexpr float EPSILON = 0.0001f;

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

// 輪は押した手と同じ側の後ろに開く（+Z を向いているとき、右手は +X 側、左手は -X 側）。
TEST(StrongestCalcTest, RingOpensOnPressedHandSide)
{
	const VEC3 feet{ 0.0f, 0.0f, 0.0f };
	const VEC3 forward{ 0.0f, 0.0f, 1.0f };
	const VEC3 right = StrongestCalcRingCenter(feet, forward, 1, 1.2f, 1.0f, 2.4f);
	const VEC3 left = StrongestCalcRingCenter(feet, forward, 0, 1.2f, 1.0f, 2.4f);
	EXPECT_NEAR(right.X, 1.2f, EPSILON);
	EXPECT_NEAR(left.X, -1.2f, EPSILON);
	EXPECT_NEAR(right.Z, -1.0f, EPSILON); // 後ろ
	EXPECT_NEAR(left.Z, -1.0f, EPSILON);
	EXPECT_NEAR(right.Y, 2.4f, EPSILON);
}

// 衝撃波は、波の先が通ったフレームに、地面にいる相手にだけ届く（跳んでいればよけられる）。
TEST(StrongestCalcTest, WaveReachesOnlyGroundedTargetsAtFront)
{
	const VEC3 center{ 0.0f, 0.0f, 0.0f };
	const VEC3 feet{ 10.0f, 0.0f, 0.0f };
	EXPECT_TRUE(StrongestCalcWaveReaches(center, 9.5f, 10.5f, feet, feet, true));
	EXPECT_FALSE(StrongestCalcWaveReaches(center, 9.5f, 10.5f, feet, feet, false)); // 跳んでいる
	EXPECT_FALSE(StrongestCalcWaveReaches(center, 8.0f, 9.0f, feet, feet, true)); // まだ届いていない
	EXPECT_FALSE(StrongestCalcWaveReaches(center, 11.0f, 12.0f, feet, feet, true)); // もう通り過ぎた
	// 波へ向かって走り、1フレームで波の内側へ入った相手にも当たる。
	EXPECT_TRUE(StrongestCalcWaveReaches(center, 10.0f, 10.4f, { 10.1f, 0.0f, 0.0f }, { 9.9f, 0.0f, 0.0f }, true));
}

// 拳の終点は、狙う向きの上下や長さにかかわらず、足元から水平に 4m・上へ 1m。
TEST(StrongestCalcTest, FistReachIsFixed)
{
	const VEC3 end = StrongestCalcFistEnd({ 1.0f, 2.0f, 3.0f }, { 20.0f, 8.0f, 0.0f }, 4.0f, 1.0f);
	EXPECT_NEAR(end.X, 5.0f, EPSILON);
	EXPECT_NEAR(end.Y, 3.0f, EPSILON);
	EXPECT_NEAR(end.Z, 3.0f, EPSILON);
}

// 急降下の着地点は、真下に足場があればその上面。足場の外なら着地点なし。
TEST(StrongestCalcTest, DiveLandingIsDirectlyBelow)
{
	const STAGE stage{ 0.0f, 0.0f, 15.0f, 15.0f, 1.0f, 2.0f, -15.0f };
	VEC3 landing{};
	EXPECT_TRUE(StrongestCalcDiveLanding(stage, { 3.0f, 6.0f, -4.0f }, landing));
	EXPECT_NEAR(landing.X, 3.0f, EPSILON);
	EXPECT_NEAR(landing.Y, 1.0f, EPSILON);
	EXPECT_NEAR(landing.Z, -4.0f, EPSILON);
	EXPECT_FALSE(StrongestCalcDiveLanding(stage, { 18.0f, 6.0f, 0.0f }, landing));
}

// 残り60秒になった瞬間に、浮島の中央に1個だけ出る。持ち主がいる間は出ず、外れたらもう一度出る。
TEST(StrongestCalcTest, CapsuleSpawnsAtSixtySecondsAndAfterDrop)
{
	STAGE stage{ 2.0f, -3.0f, 15.0f, 15.0f, 1.0f, 2.0f, -15.0f };
	StrongestCapsuleCalc calc;
	calc.Reset();
	EXPECT_FALSE(calc.Step(stage, 61, false));
	EXPECT_FALSE(calc.IsActive());
	EXPECT_TRUE(calc.Step(stage, 60, false));
	EXPECT_FALSE(calc.Step(stage, 59, false));
	EXPECT_TRUE(calc.IsActive());
	EXPECT_NEAR(calc.GetPosition().X, 2.0f, EPSILON);
	EXPECT_NEAR(calc.GetPosition().Y, 1.0f, EPSILON);
	EXPECT_NEAR(calc.GetPosition().Z, -3.0f, EPSILON);
	EXPECT_TRUE(calc.IsTouching(MakeBody(2.0f, 1.0f, -3.0f)));
	EXPECT_FALSE(calc.IsTouching(MakeBody(6.0f, 1.0f, -3.0f)));
	calc.Take();
	EXPECT_FALSE(calc.IsActive());
	EXPECT_FALSE(calc.Step(stage, 10, true));
	EXPECT_FALSE(calc.IsActive());
	EXPECT_TRUE(calc.Step(stage, 9, false));
	EXPECT_TRUE(calc.IsActive());
}

// 初回の90コマは中央にいても拾えない。再出現では止まらず、再試合ではまた止まる。
TEST(StrongestCalcTest, IntroOnlyOnFirstSpawn)
{
	StrongestCapsuleCalc calc;
	STAGE stage{};
	EXPECT_FALSE(calc.StepIntro(stage, 61));
	const CAPSULE body = MakeBody(0, 0, 0);
	for (int i = 1; i <= 90; ++i) {
		EXPECT_TRUE(calc.StepIntro(stage, 60));
		EXPECT_EQ(i, calc.GetIntroFrame());
		EXPECT_FALSE(calc.IsTouching(body));
	}
	EXPECT_FALSE(calc.StepIntro(stage, 60));
	EXPECT_TRUE(calc.IsTouching(body));
	calc.Take();
	EXPECT_FALSE(calc.StepIntro(stage, 40));
	EXPECT_TRUE(calc.Step(stage, 40, false));
	EXPECT_TRUE(calc.IsTouching(body));
	calc.Reset();
	EXPECT_TRUE(calc.StepIntro(stage, 60));
}

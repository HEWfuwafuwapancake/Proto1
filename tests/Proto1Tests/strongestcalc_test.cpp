// physics/strongestcalc.h（最強アーム）の単体テスト
#include <gtest/gtest.h>
#include "physics/strongestcalc.h"

static constexpr float EPSILON = 0.0001f;

// 立っている体（足元 x, z、高さ 1.8m、半径 0.4m）。
static CAPSULE MakeBody(float x, float y, float z)
{
	return { { x, y + 0.4f, z }, { x, y + 1.4f, z }, 0.4f };
}

// +Z へ 15m 進む、拳の半径 0.9m・腕の半径 0.45m の通り道（高さ 1m）。
static STRONGEST_FIST_PATH MakePath()
{
	return { { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 15.0f }, 0.9f, 0.45f };
}

// 拳は見た目の大きさ（横も上も 0.9m ＋体の太さ）の中の相手にだけ当たる。1フレームに大きく進んでも、間の相手をすり抜けない。
TEST(StrongestCalcTest, FistHitsInsideRadius)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_TRUE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(1.2f, 0.0f, 10.0f)));
	EXPECT_FALSE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(1.4f, 0.0f, 10.0f)));
	EXPECT_TRUE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(0.0f, 1.8f, 10.0f)));
	EXPECT_FALSE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(0.0f, 2.1f, 10.0f))); // 見た目の拳より上
	EXPECT_TRUE(StrongestCalcHitsFist(path, 0.0f, 1.0f, MakeBody(1.2f, 0.0f, 7.0f)));
}

// 拳が通りすぎた所では、腕の太さ（0.45m ＋体の太さ）の中の相手にだけ当たる。
TEST(StrongestCalcTest, FistArmHitsInsideRadius)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_TRUE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(0.8f, 0.0f, 3.0f)));
	EXPECT_FALSE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(1.0f, 0.0f, 3.0f)));
}

// 拳がまだ来ていない所の相手には、まだ当たらない。
TEST(StrongestCalcTest, FistPathGrowsWithReach)
{
	const STRONGEST_FIST_PATH path = MakePath();
	EXPECT_FALSE(StrongestCalcHitsFist(path, 0.2f, 0.3f, MakeBody(0.0f, 0.0f, 10.0f)));
	EXPECT_TRUE(StrongestCalcHitsFist(path, 0.6f, 0.7f, MakeBody(0.0f, 0.0f, 10.0f)));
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

// 浮島（一辺 60m・上の面 y = 0）。
static STAGE MakeLeapStage()
{
	return { 0.0f, 0.0f, 30.0f, 30.0f, 0.0f, 2.0f, -15.0f };
}

// 1フレームずつ最後まで進め、いちばん高い足元を返す。
static SPEAR_FLIGHT_STEP RunLeap(STRONGEST_LEAP& leap, const STAGE& stage, float& top, float& seconds)
{
	SPEAR_FLIGHT_STEP step;
	top = leap.Feet.Y;
	seconds = 0.0f;
	for (int i = 0; i < 600 && step.Event == SPEAR_FLIGHT_EVENT::Moving; ++i) {
		step = StrongestCalcStepLeap(leap, stage, 1.0f / 60.0f);
		top = fmaxf(top, leap.Feet.Y);
		seconds += 1.0f / 60.0f;
	}
	return step;
}

// 狙った足元にちょうど着く。近いほど早いが 0.6秒より早くは着かず、必ず 4.8m は上がる。
TEST(StrongestCalcTest, LeapLandsOnPointWithHeightAndTime)
{
	const STAGE stage = MakeLeapStage();
	const VEC3 from{ 0.0f, 0.0f, -25.0f };
	const float distances[] = { 0.0f, 5.0f, 22.0f, 50.0f };
	const float times[] = { 0.6f, 0.6f, 1.0f, 2.07f };
	for (int i = 0; i < 4; ++i) {
		STRONGEST_LEAP leap = StrongestCalcPlanLeap(from, { 0.0f, 0.0f, -25.0f + distances[i] });
		float top = 0.0f, seconds = 0.0f;
		const SPEAR_FLIGHT_STEP step = RunLeap(leap, stage, top, seconds);
		EXPECT_EQ(SPEAR_FLIGHT_EVENT::Landed, step.Event) << i;
		EXPECT_NEAR(-25.0f + distances[i], step.Impact.Z, 0.01f) << i;
		EXPECT_NEAR(times[i], seconds, 0.03f) << i;
		EXPECT_NEAR(4.83f, top, 0.1f) << i;
	}
}

// 高い足場を狙うと、その上まで上がってから着く。
TEST(StrongestCalcTest, LeapClearsHighGround)
{
	STAGE stage = MakeLeapStage();
	stage.Platforms[0] = { 0.0f, 10.0f, 4.0f, 4.0f, 8.0f, 0.5f };
	stage.PlatformCount = 1;
	VEC3 landing{}, aim{};
	ASSERT_TRUE(StrongestCalcLeapLanding(stage, {}, { 0.0f, 8.0f, 10.0f }, 1.7f, landing, aim));
	EXPECT_NEAR(8.3f, landing.Z, 0.001f);
	STRONGEST_LEAP leap = StrongestCalcPlanLeap({}, landing);
	float top = 0.0f, seconds = 0.0f;
	const SPEAR_FLIGHT_STEP step = RunLeap(leap, stage, top, seconds);
	EXPECT_EQ(SPEAR_FLIGHT_EVENT::Landed, step.Event);
	EXPECT_NEAR(8.0f, step.Impact.Y, 0.001f);
	EXPECT_NEAR(9.5f, top, 0.1f);
}

// 着地する足元：ふつうは相手の 1.7m 手前。空中の相手は真下、場外の相手は床の内側、手前に床がなければ相手の足元。
TEST(StrongestCalcTest, LeapLandingChoosesSafeGround)
{
	STAGE stage = MakeLeapStage();
	VEC3 landing{}, aim{};
	ASSERT_TRUE(StrongestCalcLeapLanding(stage, {}, { 0.0f, 6.0f, 10.0f }, 1.7f, landing, aim));
	EXPECT_NEAR(0.0f, landing.Y, 0.001f);
	EXPECT_NEAR(8.3f, landing.Z, 0.001f);
	ASSERT_TRUE(StrongestCalcLeapLanding(stage, {}, { 0.0f, 0.0f, 1.0f }, 1.7f, landing, aim));
	EXPECT_NEAR(0.0f, landing.Z, 0.001f); // 1.7m より近ければ、その場
	ASSERT_TRUE(StrongestCalcLeapLanding(stage, {}, { 0.0f, -3.0f, 36.0f }, 1.7f, landing, aim));
	EXPECT_NEAR(0.0f, aim.Y, 0.001f);
	EXPECT_NEAR(29.0f, aim.Z, 0.3f);
	stage.Platforms[0] = { 0.0f, 10.0f, 1.0f, 1.0f, 8.0f, 0.5f };
	stage.PlatformCount = 1;
	ASSERT_TRUE(StrongestCalcLeapLanding(stage, {}, { 0.0f, 8.0f, 9.5f }, 1.7f, landing, aim));
	EXPECT_NEAR(9.5f, landing.Z, 0.001f);
	EXPECT_NEAR(8.0f, landing.Y, 0.001f);
}

// 場外からの固定の跳躍は、向きへ 22m。予測の着地点と途中の姿は、実際の軌道と合う。
TEST(StrongestCalcTest, FixedLeapMatchesGuide)
{
	const STAGE stage = MakeLeapStage();
	STRONGEST_LEAP leap = StrongestCalcFixedLeap({ 0.0f, 0.0f, -32.0f }, { 0.0f, 0.0f, 1.0f });
	const STRONGEST_LEAP_GUIDE guide = StrongestCalcPredictLeap(leap, stage, 1.0f / 60.0f);
	float top = 0.0f, seconds = 0.0f;
	const SPEAR_FLIGHT_STEP step = RunLeap(leap, stage, top, seconds);
	EXPECT_NEAR(-10.0f, step.Impact.Z, 0.01f);
	EXPECT_TRUE(guide.Landed);
	EXPECT_NEAR(step.Impact.Z, guide.Landing.Z, EPSILON);
	EXPECT_NEAR(seconds, guide.Seconds, 0.001f);
	// 左右対称な山なりなので、2/5 と 3/5 は同じ高さで、頂点をはさんで並ぶ。
	EXPECT_NEAR(guide.Ghosts[0].Y, guide.Ghosts[1].Y, 0.05f);
	EXPECT_NEAR(-21.0f, (guide.Ghosts[0].Z + guide.Ghosts[1].Z) * 0.5f, 0.05f);
	EXPECT_LT(guide.Ghosts[2].Y, guide.Ghosts[1].Y);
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

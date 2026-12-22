#include "gtest/gtest.h"
#include "physics/spearcalc.h"

namespace
{
	constexpr float FRAME = 1.0f / 60.0f;
	const VEC3 SHOULDER{ 0.0f, 1.0f, 0.0f };
	const VEC3 FORWARD{ 0.0f, 0.0f, 1.0f };

	TENTACLE_TARGET Body(float x, float z, float y = 0.0f)
	{
		return { { { x, y + 0.5f, z }, { x, y + 1.3f, z }, 0.5f }, true };
	}

	STAGE Island(float halfDepth = 50.0f)
	{
		STAGE stage{};
		stage.HalfWidth = 50.0f;
		stage.HalfDepth = halfDepth;
		stage.OutY = -20.0f;
		return stage;
	}

	void StepFrames(SpearThrustCalc& thrust, int frames)
	{
		for (int i = 0; i < frames; ++i) thrust.Step(FRAME);
	}
}

// 各段の発生、攻撃、硬直を 60Hz で進める。手元・穂先の全段の合計と、段ごとの吹っ飛びを確かめる。
TEST(SpearCalcTest, ThreeThrustsUseSpecifiedTimingAndPower)
{
	SpearThrustCalc thrust;
	const int windup[] = { 8, 5, 8 };
	const int strike[] = { 6, 6, 8 };
	const int recover[] = { 11, 11, 11 };
	const float basePower[] = { 0.45f, 0.45f, 1.4f };
	const float tipPower[] = { 0.6f, 0.6f, 1.8f };
	float baseTotal = 0.0f;
	float tipTotal = 0.0f;
	for (int stage = 0; stage < 3; ++stage) {
		ASSERT_TRUE(thrust.CanTakeTap());
		thrust.Start();
		EXPECT_EQ(stage, thrust.GetStage());
		EXPECT_EQ(stage == 2, thrust.IsFinal());

		StepFrames(thrust, windup[stage] - 1);
		EXPECT_EQ(SPEAR_THRUST_WINDUP, thrust.GetPhase());
		EXPECT_EQ(SPEAR_THRUST_STRIKE, thrust.Step(FRAME).Entered);
		SPEAR_THRUST_HIT base, tip;
		ASSERT_TRUE(thrust.TryContact(0, SHOULDER, FORWARD, Body(0.0f, 1.5f).Body, base));
		ASSERT_TRUE(thrust.TryContact(1, SHOULDER, FORWARD, Body(0.0f, 2.7f).Body, tip));
		EXPECT_FALSE(base.Tip);
		EXPECT_TRUE(tip.Tip);
		EXPECT_FLOAT_EQ(basePower[stage], base.Power);
		EXPECT_FLOAT_EQ(tipPower[stage], tip.Power);
		EXPECT_GT(base.Up, 0.0f);
		if (stage == 2) EXPECT_GT(base.Up, 1.0f); // 最後は横より上へ強く飛ばす。
		baseTotal += base.Damage;
		tipTotal += tip.Damage;

		StepFrames(thrust, strike[stage] - 1);
		EXPECT_EQ(SPEAR_THRUST_STRIKE, thrust.GetPhase());
		EXPECT_EQ(SPEAR_THRUST_RECOVER, thrust.Step(FRAME).Entered);
		EXPECT_EQ(stage < 2, thrust.CanTakeTap());
		StepFrames(thrust, recover[stage] - 1);
		EXPECT_EQ(SPEAR_THRUST_RECOVER, thrust.GetPhase());
		EXPECT_TRUE(thrust.Step(FRAME).Finished);
	}
	EXPECT_FLOAT_EQ(15.0f, baseTotal);
	EXPECT_FLOAT_EQ(19.0f, tipTotal);
	thrust.Start();
	EXPECT_EQ(0, thrust.GetStage());
}

// 当たりの直線上に入った相手にそれぞれ1回当たり、同じ相手には次の段で再び当たる。
TEST(SpearCalcTest, ThrustHitsEachTargetOncePerStage)
{
	SpearThrustCalc thrust;
	thrust.Start();
	StepFrames(thrust, 8);
	SPEAR_THRUST_HIT hit;
	EXPECT_FALSE(thrust.TryContact(0, SHOULDER, FORWARD, Body(1.0f, 1.5f).Body, hit));
	EXPECT_TRUE(thrust.TryContact(0, SHOULDER, FORWARD, Body(0.0f, 1.5f).Body, hit));
	EXPECT_TRUE(thrust.TryContact(1, SHOULDER, FORWARD, Body(0.0f, 2.9f).Body, hit));
	EXPECT_FALSE(thrust.TryContact(0, SHOULDER, FORWARD, Body(0.0f, 1.5f).Body, hit));
	EXPECT_FALSE(thrust.TryContact(2, SHOULDER, FORWARD, Body(0.0f, 4.3f).Body, hit));

	StepFrames(thrust, 6);
	ASSERT_TRUE(thrust.CanTakeTap());
	thrust.Start();
	StepFrames(thrust, 5);
	EXPECT_TRUE(thrust.TryContact(0, SHOULDER, FORWARD, Body(0.0f, 1.5f).Body, hit));
}

// 硬直のあと0.65秒までつながる。受付が切れた場合は最初の段から出す。
TEST(SpearCalcTest, ComboWindowContinuesAfterRecoveryThenExpires)
{
	SpearThrustCalc thrust;
	thrust.Start();
	StepFrames(thrust, 8 + 6 + 11 + 38);
	thrust.Start();
	EXPECT_EQ(1, thrust.GetStage());
	StepFrames(thrust, 5 + 6 + 11 + 40);
	thrust.Start();
	EXPECT_EQ(0, thrust.GetStage());
}

// 地上の受付中でも空中では単発になり、着地してからはまた1段目を出す。
TEST(SpearCalcTest, AerialThrustDoesNotContinueGroundCombo)
{
	SpearThrustCalc thrust;
	thrust.Start();
	StepFrames(thrust, 8 + 6);
	ASSERT_TRUE(thrust.CanTakeTap());
	thrust.Start(false);
	EXPECT_TRUE(thrust.IsAerial());
	EXPECT_EQ(0, thrust.GetStage());
	StepFrames(thrust, 5 + 5);
	EXPECT_EQ(SPEAR_THRUST_RECOVER, thrust.GetPhase());
	EXPECT_FALSE(thrust.CanTakeTap());
	StepFrames(thrust, 6);
	ASSERT_TRUE(thrust.CanTakeTap());
	thrust.Start();
	EXPECT_FALSE(thrust.IsAerial());
	EXPECT_EQ(0, thrust.GetStage());
}

// 攻撃が防がれた段は、その後に硬直へ入っても次段の受付を開かない。
TEST(SpearCalcTest, BreakingComboClosesNextThrustWindow)
{
	SpearThrustCalc thrust;
	thrust.Start();
	StepFrames(thrust, 8);
	thrust.BreakCombo();
	StepFrames(thrust, 6 + 11);
	ASSERT_TRUE(thrust.CanTakeTap());
	thrust.Start();
	EXPECT_EQ(0, thrust.GetStage());
}

// 踏み込みは相手が穂先の距離に入ったときだけ止める。
TEST(SpearCalcTest, LungeStopsWhenTargetWithinTipStart)
{
	const TENTACLE_TARGET far[] = { Body(0.0f, 4.0f), Body(2.0f, 1.0f) };
	const TENTACLE_TARGET near[] = { far[0], Body(0.0f, 2.2f) };
	EXPECT_FALSE(SpearCalcShouldStopLunge(SHOULDER, FORWARD, far, 2));
	EXPECT_TRUE(SpearCalcShouldStopLunge(SHOULDER, FORWARD, near, 2));
}

// 平地では約1秒で約22m先へ着き、予測点と実移動の着地が同じになる。
TEST(SpearCalcTest, FlatFlightLandsAtPredictedPositionWithoutImpact)
{
	const STAGE stage = Island();
	const SPEAR_PREVIEW preview = SpearCalcPredictFlight(stage, {}, FORWARD, FRAME);
	SPEAR_FLIGHT flight = SpearCalcStartFlight({}, FORWARD);
	SPEAR_FLIGHT_STEP step;
	int frames = 0;
	for (; frames < 120 && step.Event == SPEAR_FLIGHT_EVENT::Moving; ++frames) {
		step = SpearCalcStepFlight(flight, stage, FRAME);
	}
	ASSERT_TRUE(preview.Landed);
	ASSERT_GT(preview.Count, 1);
	EXPECT_EQ(SPEAR_FLIGHT_EVENT::Landed, step.Event);
	EXPECT_TRUE(step.OnGround);
	EXPECT_NEAR(1.0f, frames * FRAME, 0.04f);
	EXPECT_NEAR(22.0f, flight.Feet.Z, 0.6f);
	EXPECT_FLOAT_EQ(preview.Points[preview.Count - 1].Z, flight.Feet.Z);
	EXPECT_FLOAT_EQ(preview.Points[preview.Count - 1].Y, flight.Feet.Y);
}

// 速さの倍率 1.5 では、同じ約22m先へ 1/1.5 の時間（約0.67秒）で着く。
TEST(SpearCalcTest, FasterFlightKeepsLandingPointInShorterTime)
{
	const STAGE stage = Island();
	SPEAR_FLIGHT flight = SpearCalcStartFlight({}, FORWARD, 1.5f);
	SPEAR_FLIGHT_STEP step;
	int frames = 0;
	for (; frames < 120 && step.Event == SPEAR_FLIGHT_EVENT::Moving; ++frames) {
		step = SpearCalcStepFlight(flight, stage, FRAME);
	}
	EXPECT_EQ(SPEAR_FLIGHT_EVENT::Landed, step.Event);
	EXPECT_NEAR(1.0f / 1.5f, frames * FRAME, 0.04f);
	EXPECT_NEAR(22.0f, flight.Feet.Z, 0.6f);
	EXPECT_TRUE(SpearCalcPredictFlight(stage, {}, FORWARD, FRAME, 1.5f).Landed);
}

// 高台の上で着地が早まり、浮島の外へ向けたときは着地できない。空中から足場へ復帰できる。
TEST(SpearCalcTest, PreviewFindsPlatformsAndRingOut)
{
	STAGE stage = Island();
	stage.PlatformCount = 1;
	stage.Platforms[0] = { 0.0f, 16.0f, 4.0f, 4.0f, 3.0f, 0.2f };
	const SPEAR_PREVIEW high = SpearCalcPredictFlight(stage, {}, FORWARD, FRAME);
	ASSERT_TRUE(high.Landed);
	EXPECT_FLOAT_EQ(3.0f, high.Points[high.Count - 1].Y);
	EXPECT_LT(high.Points[high.Count - 1].Z, 20.0f);

	stage = Island(10.0f);
	EXPECT_FALSE(SpearCalcPredictFlight(stage, {}, FORWARD, FRAME).Landed);
	const SPEAR_PREVIEW recovery = SpearCalcPredictFlight(stage, { 0.0f, -1.0f, -17.0f }, FORWARD, FRAME);
	ASSERT_TRUE(recovery.Landed);
	EXPECT_FLOAT_EQ(0.0f, recovery.Points[recovery.Count - 1].Y);
}

// 高い壁の側面があれば、予測軌道は壁の手前で止まり、下の床に着く。
TEST(SpearCalcTest, PreviewRespectsTerrainWall)
{
	STAGE stage = Island();
	stage.HasTerrain = true;
	stage.RegionCount = 2;
	stage.Regions[0] = { -8.0f, 8.0f, 10.0f, 14.0f, 0.0f, 8.0f, 0.0f, 0.0f, true, STAGE_SURFACE_BLOCK };
	stage.Regions[1] = { -50.0f, 50.0f, -50.0f, 50.0f, 0.0f, 0.0f, 0.0f, 0.0f, true, STAGE_SURFACE_FLOOR };
	const SPEAR_PREVIEW preview = SpearCalcPredictFlight(stage, {}, FORWARD, FRAME);
	ASSERT_TRUE(preview.Landed);
	const VEC3 landing = preview.Points[preview.Count - 1];
	EXPECT_FLOAT_EQ(0.0f, landing.Y);
	EXPECT_GT(landing.Z, 8.0f);
	EXPECT_LT(landing.Z, 10.0f);
}

// 再入力すると水平方向を止め、1フレームで敵を通り越す速さでも最初の敵で止まる。
TEST(SpearCalcTest, DiveSweepsStraightDownAndStopsAtFirstEnemy)
{
	const TENTACLE_TARGET targets[] = { Body(0.0f, 4.0f, 1.0f), Body(0.0f, 4.0f, 4.0f) };
	SPEAR_FLIGHT flight = SpearCalcStartFlight({ 0.0f, 8.0f, 4.0f }, FORWARD);
	SpearCalcStartDive(flight);
	const SPEAR_FLIGHT_STEP step = SpearCalcStepFlight(flight, Island(), 0.20f, Body(0.0f, 4.0f, 8.0f).Body, targets, 2);
	EXPECT_EQ(SPEAR_FLIGHT_EVENT::Impact, step.Event);
	EXPECT_FALSE(step.OnGround);
	EXPECT_FLOAT_EQ(4.0f, flight.Feet.Z);
	EXPECT_NEAR(5.8f, flight.Feet.Y, 0.01f);
	EXPECT_NEAR(5.8f, step.Impact.Y, 0.01f);
}

// 敵への接触より地面が先なら、落下攻撃は地面を中心に出る。
TEST(SpearCalcTest, DiveImpactsGroundBeforeEnemyBelowIt)
{
	const TENTACLE_TARGET targets[] = { Body(0.0f, 4.0f, -4.0f) };
	SPEAR_FLIGHT flight = SpearCalcStartFlight({ 0.0f, 1.0f, 4.0f }, FORWARD);
	SpearCalcStartDive(flight);
	const SPEAR_FLIGHT_STEP step = SpearCalcStepFlight(flight, Island(), 0.20f, Body(0.0f, 4.0f, 1.0f).Body, targets, 1);
	EXPECT_EQ(SPEAR_FLIGHT_EVENT::Impact, step.Event);
	EXPECT_TRUE(step.OnGround);
	EXPECT_FLOAT_EQ(0.0f, step.Impact.Y);
	EXPECT_FLOAT_EQ(4.0f, step.Impact.Z);
}

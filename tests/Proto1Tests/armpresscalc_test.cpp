#include <gtest/gtest.h>
#include "physics/armpresscalc.h"

static constexpr float ARM_PRESS_DT = 1.0f / 60.0f;

// 0.25 秒になる前に離すと、そのフレームだけ単押しになる。
TEST(ArmPressCalcTest, ReleasesAsTapBeforeThreshold)
{
	ArmPressCalc press;
	for (int frame = 0; frame < 14; ++frame) {
		const ARM_INPUT input = press.Step(true, ARM_PRESS_DT);
		EXPECT_TRUE(input.Pressed);
		EXPECT_FALSE(input.Tap);
		EXPECT_FALSE(input.HoldStarted);
	}
	const ARM_INPUT release = press.Step(false, ARM_PRESS_DT);
	EXPECT_TRUE(release.Tap);
	EXPECT_FALSE(release.Pressed);
	EXPECT_FALSE(release.HoldStarted);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).Tap);
}

// 60 fps では15フレーム目に長押しが始まり、その後は押下中だけが続く。
TEST(ArmPressCalcTest, StartsHoldOnceAtThreshold)
{
	ArmPressCalc press;
	for (int frame = 0; frame < 14; ++frame) press.Step(true, ARM_PRESS_DT);
	const ARM_INPUT start = press.Step(true, ARM_PRESS_DT);
	EXPECT_TRUE(start.HoldStarted);
	EXPECT_TRUE(start.Pressed);
	EXPECT_FALSE(start.Tap);

	const ARM_INPUT held = press.Step(true, ARM_PRESS_DT);
	EXPECT_FALSE(held.HoldStarted);
	EXPECT_TRUE(held.Pressed);
	EXPECT_FALSE(held.Tap);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).Tap);
}

// 長押しを渡したあとに離すと、そのフレームだけ長押しの離しになる（単押しにはならない）。
TEST(ArmPressCalcTest, TriggersHoldOnceOnRelease)
{
	ArmPressCalc press;
	for (int frame = 0; frame < 20; ++frame) EXPECT_FALSE(press.Step(true, ARM_PRESS_DT).HoldTriggered);
	const ARM_INPUT release = press.Step(false, ARM_PRESS_DT);
	EXPECT_TRUE(release.HoldTriggered);
	EXPECT_FALSE(release.Tap);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).HoldTriggered);
}

// 長押しの途中で中断（Reset）したら、離しても長押しの離しにならない。
TEST(ArmPressCalcTest, CancelledHoldDoesNotRelease)
{
	ArmPressCalc press;
	for (int frame = 0; frame < 20; ++frame) press.Step(true, ARM_PRESS_DT);
	press.Reset(true);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).HoldTriggered);
}

// ため段階なし、ナックル、ハンマー、モーニングスターの上限は、長押し開始から数える。
TEST(ArmPressCalcTest, AutoTriggersAfterChargeAndTwoSeconds)
{
	const float chargeSeconds[] = { 0.0f, 0.3f, 0.9f, 1.5f };
	const int targetFrames[] = { 135, 153, 189, 225 };
	for (int arm = 0; arm < 4; ++arm) {
		ArmPressCalc press;
		const ARM_HOLD_TIMING timing{ chargeSeconds[arm] };
		for (int frame = 1; frame < targetFrames[arm]; ++frame) {
			EXPECT_FALSE(press.WillTriggerHold(true, ARM_PRESS_DT));
			EXPECT_FALSE(press.Step(true, ARM_PRESS_DT, true, true, timing).HoldTriggered);
		}
		EXPECT_TRUE(press.WillTriggerHold(true, ARM_PRESS_DT));
		const ARM_INPUT trigger = press.Step(true, ARM_PRESS_DT, true, true, timing);
		EXPECT_TRUE(trigger.Pressed);
		EXPECT_TRUE(trigger.HoldTriggered);
		for (int frame = 0; frame < 135; ++frame) {
			const ARM_INPUT held = press.Step(true, ARM_PRESS_DT, true, true, timing);
			EXPECT_FALSE(held.HoldStarted);
			EXPECT_FALSE(held.HoldTriggered);
		}
		const ARM_INPUT release = press.Step(false, ARM_PRESS_DT);
		EXPECT_FALSE(release.HoldTriggered);
		EXPECT_FALSE(release.Tap);
	}
}

// ガードと発動期限が重なっても、中断を先に処理すると発動せず、次の押下から受け付ける。
TEST(ArmPressCalcTest, CancellingOnDeadlineDiscardsTheHold)
{
	ArmPressCalc press;
	for (int frame = 1; frame < 135; ++frame) press.Step(true, ARM_PRESS_DT);
	ASSERT_TRUE(press.WillTriggerHold(true, ARM_PRESS_DT));
	press.Reset(true);
	EXPECT_FALSE(press.Step(true, ARM_PRESS_DT).HoldTriggered);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).HoldTriggered);
	press.Step(true, ARM_PRESS_DT);
	EXPECT_TRUE(press.Step(false, ARM_PRESS_DT).Tap);
}

// 中断前に押した入力は離して捨て、押し直すと再び単押しになる。
TEST(ArmPressCalcTest, CancelledPressMustBeReleasedBeforeRearming)
{
	ArmPressCalc press;
	press.Step(true, ARM_PRESS_DT);
	press.Reset(true);
	for (int frame = 0; frame < 15; ++frame) {
		EXPECT_FALSE(press.Step(true, ARM_PRESS_DT).HoldStarted);
	}
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT).Tap);
	press.Step(true, ARM_PRESS_DT);
	EXPECT_TRUE(press.Step(false, ARM_PRESS_DT).Tap);
}

// 腕の動作中に押した単押しは覚えておき、受け付けられるようになったフレームで渡す。
TEST(ArmPressCalcTest, BuffersTapWhileArmIsBusy)
{
	ArmPressCalc press;
	press.Step(true, ARM_PRESS_DT, false, false);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT, false, false).Tap);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT, false, false).Tap);
	EXPECT_TRUE(press.Step(false, ARM_PRESS_DT, true, true).Tap);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT, true, true).Tap);
}

// 覚えておく時間（0.2 秒）を過ぎた単押しは捨てる。
TEST(ArmPressCalcTest, DropsBufferedTapAfterWindow)
{
	ArmPressCalc press;
	press.Step(true, ARM_PRESS_DT, false, false);
	press.Step(false, ARM_PRESS_DT, false, false);
	for (int frame = 0; frame < 13; ++frame) press.Step(false, ARM_PRESS_DT, false, false);
	EXPECT_FALSE(press.Step(false, ARM_PRESS_DT, true, true).Tap);
}

// 腕の動作中に長押しに達しても消さず、押し続けていれば受け付けられたフレームで始める。
TEST(ArmPressCalcTest, HoldWaitsUntilArmIsReady)
{
	ArmPressCalc press;
	for (int frame = 0; frame < 20; ++frame) {
		EXPECT_FALSE(press.Step(true, ARM_PRESS_DT, false, false).HoldStarted);
	}
	EXPECT_TRUE(press.Step(true, ARM_PRESS_DT, true, true).HoldStarted);
	EXPECT_FALSE(press.Step(true, ARM_PRESS_DT, true, true).HoldStarted);
}

// ためゲージ：長押しが始まるまでは -1、始まってから最大ため（ここでは 0.5 秒）まで 0→1 に増え、離すと -1 に戻る。
TEST(ArmPressCalcTest, ChargeRatioRisesFromHoldStartToFull)
{
	ArmPressCalc press;
	const ARM_HOLD_TIMING timing{ 0.5f, false };
	press.Step(true, ARM_PRESS_DT, true, true, timing);
	EXPECT_FLOAT_EQ(-1.0f, press.GetChargeRatio());
	while (!press.Step(true, ARM_PRESS_DT, true, true, timing).HoldStarted) {}
	EXPECT_NEAR(0.0f, press.GetChargeRatio(), 0.001f);
	for (int frame = 0; frame < 15; ++frame) press.Step(true, ARM_PRESS_DT, true, true, timing);
	EXPECT_NEAR(0.5f, press.GetChargeRatio(), 0.01f);
	for (int frame = 0; frame < 30; ++frame) press.Step(true, ARM_PRESS_DT, true, true, timing);
	EXPECT_FLOAT_EQ(1.0f, press.GetChargeRatio());
	press.Step(false, ARM_PRESS_DT, true, true, timing);
	EXPECT_FLOAT_EQ(-1.0f, press.GetChargeRatio());
}

// ため段階のない腕（触手・刀など）はゲージを出さない。
TEST(ArmPressCalcTest, ChargeRatioIsNegativeWithoutChargeStage)
{
	ArmPressCalc press;
	while (!press.Step(true, ARM_PRESS_DT).HoldStarted) {}
	EXPECT_FLOAT_EQ(-1.0f, press.GetChargeRatio());
}

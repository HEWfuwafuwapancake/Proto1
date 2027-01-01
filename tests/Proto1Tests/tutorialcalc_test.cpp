#include <gtest/gtest.h>
#include "physics/tutorialcalc.h"

// 手を止めても最後の32秒は自由に使える。時間で進んだだけの操作にはスタンプを押さない。
TEST(TutorialCalcTest, IdleStillReachesFreePractice)
{
	TutorialCalc practice;
	practice.Step(7.99f, {});
	EXPECT_EQ(TutorialStep::Move, practice.GetStep());
	practice.Step(8, {});
	EXPECT_EQ(TutorialStep::Jump, practice.GetStep());
	practice.Step(13, {});
	EXPECT_EQ(TutorialStep::Dash, practice.GetStep());
	practice.Step(18, {});
	EXPECT_EQ(TutorialStep::Attack, practice.GetStep());
	practice.Step(27.99f, {});
	EXPECT_EQ(TutorialStep::Attack, practice.GetStep());
	practice.Step(28, {});
	EXPECT_EQ(TutorialStep::Free, practice.GetStep());
	EXPECT_FALSE(practice.GetDone().Jumped);
	EXPECT_FALSE(practice.GetDone().Held);
}

// 順番より先に試した操作も残す。長押しは発動して初めて達成となる。
TEST(TutorialCalcTest, EarlyActionsAreRetainedAcrossLessons)
{
	TutorialCalc practice;
	practice.Step(1, { true, true, true, true });
	EXPECT_EQ(TutorialStep::Move, practice.GetStep());
	practice.Step(3, {});
	EXPECT_EQ(TutorialStep::Jump, practice.GetStep());
	practice.Step(6, {});
	EXPECT_EQ(TutorialStep::Dash, practice.GetStep());
	practice.Step(8, {});
	EXPECT_EQ(TutorialStep::Attack, practice.GetStep());
	TUTORIAL_ACTIONS attack{};
	attack.Tapped = attack.Hit = true;
	practice.Step(12, attack);
	EXPECT_EQ(TutorialStep::Attack, practice.GetStep());
	attack = {};
	attack.Held = true;
	practice.Step(13, attack);
	EXPECT_EQ(TutorialStep::Free, practice.GetStep());
	EXPECT_TRUE(practice.GetDone().Jumped);
	EXPECT_TRUE(practice.GetDone().Hit);
}

// 移動と視点は別のフレームで操作してもよい。腕のボタンを試しただけでは命中にならない。
TEST(TutorialCalcTest, SeparateInputsAndHitAreRequired)
{
	TutorialCalc practice;
	practice.Step(3, { true });
	EXPECT_EQ(TutorialStep::Move, practice.GetStep());
	practice.Step(4, { false, true });
	EXPECT_EQ(TutorialStep::Jump, practice.GetStep());
	EXPECT_FLOAT_EQ(4, practice.GetStart());
	practice.Step(13, {});
	practice.Step(18, {});
	TUTORIAL_ACTIONS arms{};
	arms.Tapped = arms.Held = true;
	practice.Step(22, arms);
	EXPECT_EQ(TutorialStep::Attack, practice.GetStep());
	EXPECT_FALSE(practice.GetDone().Hit);
	arms = {};
	arms.Hit = true;
	practice.Step(23, arms);
	EXPECT_EQ(TutorialStep::Free, practice.GetStep());
}

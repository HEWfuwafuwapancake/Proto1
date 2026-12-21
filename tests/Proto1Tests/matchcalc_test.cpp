// physics/matchcalc.h（試合の流れの計算）の単体テスト
#include <gtest/gtest.h>
#include "physics/matchcalc.h"

namespace Proto1Tests
{
	static constexpr float DT = 1.0f / 60.0f;	// 1フレームの秒数（ゲームと同じ）

	// 始めは試合中・0 点・残り 90 秒
	TEST(MatchCalcTest, Start_InitialState)
	{
		MatchCalc match{};
		match.Start(90.0f, 5);
		EXPECT_TRUE(match.GetState() == MATCH_STATE_PLAYING);
		EXPECT_EQ(0, match.GetScore());
		EXPECT_EQ(90, match.GetDisplaySeconds());
	}

	// 開始のカウントダウン：数字なし → 3 → 2 → 1 → はじめ！ を 60 フレームずつ出し、制限時間は「はじめ！」から減り始める
	TEST(MatchCalcTest, Countdown_SignsThenTimerStarts)
	{
		MatchCalc match{};
		match.Start(90.0f, 0, true);
		const MATCH_SIGN signs[] = { MATCH_SIGN_READY, MATCH_SIGN_3, MATCH_SIGN_2, MATCH_SIGN_1 };
		for (int frame = 0; frame < 240; ++frame) {
			EXPECT_EQ(signs[frame / 60], match.GetSign()) << frame;
			EXPECT_EQ(MATCH_STATE_COUNTDOWN, match.GetState()) << frame;
			EXPECT_EQ(frame == 239 ? MATCH_EVENT_STARTED : MATCH_EVENT_NONE, match.Step(DT, 0)) << frame;
		}
		EXPECT_EQ(MATCH_STATE_PLAYING, match.GetState());
		EXPECT_FLOAT_EQ(90.0f, match.GetTimer().Remaining);
		for (int frame = 0; frame < 60; ++frame) {
			EXPECT_EQ(MATCH_SIGN_GO, match.GetSign()) << frame;
			match.Step(DT, 0);
		}
		EXPECT_EQ(MATCH_SIGN_NONE, match.GetSign());
		EXPECT_NEAR(89.0f, match.GetTimer().Remaining, 0.001f);
	}

	// 場外の回数が 1 増えたら +1（始めの回数が 0 でなくても、増えた分だけ）
	TEST(MatchCalcTest, Step_OneOut_AddsOne)
	{
		MatchCalc match{};
		match.Start(90.0f, 5);
		EXPECT_TRUE(match.Step(DT, 5) == MATCH_EVENT_NONE);
		EXPECT_TRUE(match.Step(DT, 6) == MATCH_EVENT_SCORED);
		EXPECT_EQ(1, match.GetScore());
		// 回数が増えなければ、それ以上は増えない
		EXPECT_TRUE(match.Step(DT, 6) == MATCH_EVENT_NONE);
		EXPECT_EQ(1, match.GetScore());
	}

	// 同じフレームに 2 体落ちたら +2
	TEST(MatchCalcTest, Step_TwoOutsInOneFrame_AddsTwo)
	{
		MatchCalc match{};
		match.Start(90.0f, 0);
		match.Step(DT, 2);
		EXPECT_EQ(2, match.GetScore());
	}

	// 時間切れは 1 回だけ返り、状態が終わりになる
	TEST(MatchCalcTest, Step_TimeUp_ReturnedOnce)
	{
		MatchCalc match{};
		match.Start(1.0f, 0);
		EXPECT_TRUE(match.Step(0.5f, 0) == MATCH_EVENT_NONE);
		EXPECT_TRUE(match.Step(0.5f, 0) == MATCH_EVENT_TIME_UP);
		EXPECT_TRUE(match.GetState() == MATCH_STATE_FINISHED);
		EXPECT_EQ(0, match.GetDisplaySeconds());
		EXPECT_TRUE(match.Step(0.5f, 0) == MATCH_EVENT_NONE);
	}

	// 時間切れと同じフレームの場外は得点に入る
	TEST(MatchCalcTest, Step_OutOnTimeUpFrame_Counts)
	{
		MatchCalc match{};
		match.Start(0.5f, 0);
		EXPECT_TRUE(match.Step(0.5f, 1) == MATCH_EVENT_TIME_UP);
		EXPECT_EQ(1, match.GetScore());
	}

	// 時間切れのあとは、場外が増えても得点しない
	TEST(MatchCalcTest, Step_AfterTimeUp_NoScore)
	{
		MatchCalc match{};
		match.Start(0.5f, 0);
		match.Step(0.5f, 0);
		match.Step(DT, 3);
		EXPECT_EQ(0, match.GetScore());
	}

	// もう一度始めると最初に戻る
	TEST(MatchCalcTest, Start_AfterFinished_Resets)
	{
		MatchCalc match{};
		match.Start(0.5f, 0);
		match.Step(0.5f, 2);
		match.Start(90.0f, 0);
		EXPECT_TRUE(match.GetState() == MATCH_STATE_PLAYING);
		EXPECT_EQ(0, match.GetScore());
		EXPECT_EQ(90, match.GetDisplaySeconds());
	}

	// 表示する秒数は切り上げ（残り 0.01 秒でも 1）。90 秒を 1/60 秒ずつ進めて、ちょうど 5400 フレームで終わる
	TEST(MatchCalcTest, DisplaySeconds_RoundsUp)
	{
		MatchCalc match{};
		match.Start(90.0f, 0);
		match.Step(DT, 0);
		EXPECT_EQ(90, match.GetDisplaySeconds());
		for (int i = 0; i < 60; i++) {
			match.Step(DT, 0);
		}
		EXPECT_EQ(89, match.GetDisplaySeconds());

		match.Start(1.0f, 0);
		match.Step(0.99f, 0);
		EXPECT_EQ(1, match.GetDisplaySeconds());
	}
}

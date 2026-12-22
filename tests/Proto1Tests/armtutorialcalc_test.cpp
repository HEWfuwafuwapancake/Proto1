// 腕のチュートリアル映像の、素材の読み取り・再生の進み方・流してよいかの計算（DirectX なし）
#include <gtest/gtest.h>
#include "physics/armtutorialcalc.h"

namespace Proto1Tests
{
	// 単押し 10 コマ（3 で押して 5 で離す）・長押し 20 コマ（0 から押して 8 で離す）、1秒 10 コマの素材
	static const char CLIP_TEXT[] =
		"# 触手\n"
		"frame_width 256\nframe_height 144\ncolumns 8\nfps 10\n"
		"tap_frames 10\ntap_press 3\ntap_release 5\n"
		"hold_frames 20\nhold_press 0\nhold_release 8\n";

	static ARM_TUTORIAL_CLIP MakeClip()
	{
		ARM_TUTORIAL_CLIP clip;
		ArmTutorialCalcParseClip(CLIP_TEXT, clip);
		return clip;
	}

	// 素材の .txt を読むと、すべての値が入る。押す・離すは何回でも並べられる（ナックルの3段など）。
	TEST(ArmTutorialCalcTest, ParseClipReadsAllValues)
	{
		ARM_TUTORIAL_CLIP clip;
		ASSERT_TRUE(ArmTutorialCalcParseClip(CLIP_TEXT, clip));
		EXPECT_EQ(256, clip.FrameWidth);
		EXPECT_EQ(8, clip.Columns);
		EXPECT_EQ(10, clip.Tap.Frames);
		EXPECT_EQ(5, clip.Tap.Release[0]);
		EXPECT_EQ(20, clip.Hold.Frames);
		EXPECT_EQ(8, clip.Hold.Release[0]);
		std::string multi = CLIP_TEXT;
		multi.replace(multi.find("tap_press 3\ntap_release 5"), 25, "tap_press 1 4 7\ntap_release 3 6 9");
		ASSERT_TRUE(ArmTutorialCalcParseClip(multi, clip));
		EXPECT_EQ(3, clip.Tap.PressCount);
		EXPECT_EQ(7, clip.Tap.Press[2]);
		EXPECT_EQ(9, clip.Tap.Release[2]);
	}

	// 離すコマが区間の外にある素材や、名前が足りない素材は読まない（流さない）。
	TEST(ArmTutorialCalcTest, ParseClipRejectsBrokenTiming)
	{
		ARM_TUTORIAL_CLIP clip;
		std::string broken = CLIP_TEXT;
		broken.replace(broken.find("hold_release 8"), 14, "hold_release 30");
		EXPECT_FALSE(ArmTutorialCalcParseClip(broken, clip));
		EXPECT_FALSE(ArmTutorialCalcParseClip("frame_width 256\n", clip));
		std::string overlap = CLIP_TEXT; // 2回目を押す前に1回目を離していない
		overlap.replace(overlap.find("tap_press 3\ntap_release 5"), 25, "tap_press 1 4\ntap_release 5 6");
		EXPECT_FALSE(ArmTutorialCalcParseClip(overlap, clip));
	}

	// 拾った演出を待ってから、単押し（押すコマでボタンが沈む）→ 長押し（押している間ゲージが増える）→ フェード → 終わり の順に進む。
	TEST(ArmTutorialCalcTest, PlayerRunsWaitTapHoldFadeInOrder)
	{
		ArmTutorialPlayer player;
		player.Start(MakeClip(), 1.0f);
		player.Step(0.5f);
		EXPECT_EQ(ARM_TUTORIAL_PHASE_WAIT, player.GetPhase());
		EXPECT_FALSE(player.GetView().Visible);

		player.Step(0.85f); // 見せ始めてから 0.35 秒：単押しの 3 コマ目（押している）
		ARM_TUTORIAL_VIEW view = player.GetView();
		EXPECT_EQ(ARM_TUTORIAL_PHASE_TAP, player.GetPhase());
		EXPECT_EQ(3, view.SheetFrame);
		EXPECT_TRUE(view.Pressed);
		EXPECT_FLOAT_EQ(1.0f, view.Reveal);

		player.Step(1.1f); // 単押しの区間（1 秒）を越え、長押しの 0.45 秒：4 コマ目（押している途中）
		view = player.GetView();
		EXPECT_EQ(ARM_TUTORIAL_PHASE_HOLD, player.GetPhase());
		EXPECT_EQ(10 + 4, view.SheetFrame);
		EXPECT_TRUE(view.Pressed);
		EXPECT_NEAR(0.45f / 0.8f, view.HoldCharge, 0.01f);

		player.Step(1.7f); // 長押しの区間（2 秒）を越えてフェードへ
		view = player.GetView();
		EXPECT_EQ(ARM_TUTORIAL_PHASE_FADE, player.GetPhase());
		EXPECT_EQ(10 + 19, view.SheetFrame);
		EXPECT_FALSE(view.Pressed);
		EXPECT_LT(view.Alpha, 1.0f);

		player.Step(ArmTutorialPlayer::FADE_SECONDS);
		EXPECT_FALSE(player.IsPlaying());
	}

	// 短い区間は、あいだの塗りつぶしも数えて決めた秒数に届くまでの回数にする（長い区間は 1 回）。
	TEST(ArmTutorialCalcTest, RepeatCountReachesMinSeconds)
	{
		EXPECT_EQ(1, ArmTutorialCalcRepeatCount(20, 10, 2, 2.0f));
		EXPECT_EQ(2, ArmTutorialCalcRepeatCount(10, 10, 2, 2.0f)); // 10 + 2 + 10 = 22 コマ
		EXPECT_EQ(3, ArmTutorialCalcRepeatCount(6, 10, 2, 2.0f));  // 6 + 2 + 6 + 2 + 6 = 22 コマ（2 回では 14）
	}

	// くり返す区間は、1 回目 → 塗りつぶし → 2 回目（押すコマも、ためのゲージもまた最初から）と進み、そのあと次の区間へ。
	TEST(ArmTutorialCalcTest, PlayerRepeatsSectionWithSeparator)
	{
		std::string text = CLIP_TEXT;
		text += "tap_repeat 2\n";
		ARM_TUTORIAL_CLIP clip;
		ASSERT_TRUE(ArmTutorialCalcParseClip(text, clip));
		EXPECT_EQ(2, clip.Tap.Repeat);
		EXPECT_EQ(0, clip.Hold.Repeat); // 書いていない区間は 0（流す側が決める）
		clip.SeparatorFrames = 2;
		ArmTutorialPlayer player;
		player.Start(clip, 0.0f);
		player.Step(1.05f); // 1 回目（10 コマ）のすぐあと：塗りつぶし
		EXPECT_TRUE(player.GetView().Separator);
		player.Step(0.5f);  // 2 回目の 3 コマ目（押している）
		ARM_TUTORIAL_VIEW view = player.GetView();
		EXPECT_FALSE(view.Separator);
		EXPECT_EQ(3, view.SheetFrame);
		EXPECT_TRUE(view.Pressed);
		player.Step(0.8f);  // 単押しの全体（2.2 秒）を越えて長押しへ
		EXPECT_EQ(ARM_TUTORIAL_PHASE_HOLD, player.GetPhase());
	}

	// マスクが開ききるまでは1コマ目で止める。単押し → 長押しの切り替えは、塗りつぶしが下から上書き → 塗りつぶし →
	// 長押しの1コマ目が下から上書き → 1コマ止める → 進める、の順。
	TEST(ArmTutorialCalcTest, PlayerSwitchesWithFillWipeAndStill)
	{
		ARM_TUTORIAL_CLIP clip = MakeClip();
		clip.WaitForReveal = true;
		clip.SwitchFrames = 2;
		clip.HoldStillFrames = 1;
		ArmTutorialPlayer player;
		player.Start(clip, 0.0f);
		player.Step(0.12f); // マスクが開いている途中：1コマ目のまま
		EXPECT_EQ(0, player.GetView().SheetFrame);
		player.Step(1.07f); // 単押し（0.15 + 1 秒）のすぐあと：塗りつぶしが下から半分ほど上書き
		ARM_TUTORIAL_VIEW view = player.GetView();
		EXPECT_EQ(ARM_TUTORIAL_PHASE_HOLD, player.GetPhase());
		EXPECT_TRUE(view.WipeSeparator);
		EXPECT_NEAR(0.5f, view.Wipe, 0.05f);
		EXPECT_EQ(9, view.SheetFrame);
		player.Step(0.11f); // 塗りつぶしだけ
		view = player.GetView();
		EXPECT_TRUE(view.Separator);
		EXPECT_FLOAT_EQ(0.0f, view.Wipe);
		player.Step(0.09f); // 長押しの1コマ目が下から上書き
		view = player.GetView();
		EXPECT_FALSE(view.WipeSeparator);
		EXPECT_EQ(10, view.WipeSheetFrame);
		EXPECT_GT(view.Wipe, 0.0f);
		player.Step(0.09f); // 長押しの1コマ目で止めている（まだ押していない）
		view = player.GetView();
		EXPECT_FALSE(view.Separator);
		EXPECT_EQ(10, view.SheetFrame);
		EXPECT_FALSE(view.Pressed);
		player.Step(0.1f); // 進め始めた：1コマ目で押している
		EXPECT_TRUE(player.GetView().Pressed);
	}

	// くり返しのあいだも切り替えと同じ見せ方にすると、単押しは上から上書き → 塗りつぶし → 1コマ目を上から上書き → 1コマ止める → 2回目、と進む。
	TEST(ArmTutorialCalcTest, PlayerRepeatsLikeSwitchFromTopForTap)
	{
		std::string text = CLIP_TEXT;
		text += "tap_repeat 2\n";
		ARM_TUTORIAL_CLIP clip;
		ASSERT_TRUE(ArmTutorialCalcParseClip(text, clip));
		clip.SwitchFrames = 2;
		clip.HoldStillFrames = 1;
		clip.RepeatLikeSwitch = true;
		ArmTutorialPlayer player;
		player.Start(clip, 0.0f);
		player.Step(1.04f); // 1回目（10 コマ）のすぐあと：塗りつぶしが上から半分ほど上書き
		ARM_TUTORIAL_VIEW view = player.GetView();
		EXPECT_TRUE(view.WipeSeparator);
		EXPECT_TRUE(view.WipeFromTop);
		EXPECT_NEAR(0.5f, view.Wipe, 0.05f);
		EXPECT_EQ(9, view.SheetFrame);
		player.Step(0.2f);  // 1コマ目が上から上書き
		view = player.GetView();
		EXPECT_FALSE(view.WipeSeparator);
		EXPECT_EQ(0, view.WipeSheetFrame);
		player.Step(0.09f); // 1コマ目で止めている
		view = player.GetView();
		EXPECT_EQ(0, view.SheetFrame);
		EXPECT_FALSE(view.Pressed);
		player.Step(0.4f);  // 2回目の 3 コマ目（押している）
		view = player.GetView();
		EXPECT_EQ(3, view.SheetFrame);
		EXPECT_TRUE(view.Pressed);
		EXPECT_EQ(ARM_TUTORIAL_PHASE_TAP, player.GetPhase());
	}

	// 黒くしないときは、くり返しのあいだは最後のコマ → 1コマ目で1コマずつ止め、単押し → 長押しはクロスフェードで替わる。
	TEST(ArmTutorialCalcTest, PlayerStillsAndCrossfadesWithoutFill)
	{
		std::string text = CLIP_TEXT;
		text += "tap_repeat 2\n";
		ARM_TUTORIAL_CLIP clip;
		ASSERT_TRUE(ArmTutorialCalcParseClip(text, clip));
		clip.SwitchFrames = 2;
		clip.HoldStillFrames = 1;
		clip.RepeatLikeSwitch = true;
		clip.SwitchFill = false;
		ArmTutorialPlayer player;
		player.Start(clip, 0.0f);
		player.Step(1.05f); // 1回目のすぐあと：最後のコマで止めている
		ARM_TUTORIAL_VIEW view = player.GetView();
		EXPECT_EQ(9, view.SheetFrame);
		EXPECT_FALSE(view.Separator);
		player.Step(0.1f);  // 1コマ目で止めている
		view = player.GetView();
		EXPECT_EQ(0, view.SheetFrame);
		EXPECT_FALSE(view.Pressed);
		player.Step(0.4f);  // 2回目の 3 コマ目（押している）
		view = player.GetView();
		EXPECT_EQ(3, view.SheetFrame);
		EXPECT_TRUE(view.Pressed);
		player.Step(0.79f); // 単押し（2.2 秒）のあと 0.14 秒：単押しの最後 → 長押しの1コマ目へ半分ほど
		view = player.GetView();
		EXPECT_EQ(ARM_TUTORIAL_PHASE_HOLD, player.GetPhase());
		EXPECT_FALSE(view.Separator);
		EXPECT_EQ(9, view.SheetFrame);
		EXPECT_EQ(10, view.BlendSheetFrame);
		EXPECT_NEAR(0.5f, view.Blend, 0.05f);
	}

	// 見せ始めはマスクが少しずつ開く。止めるとすぐ消える。
	TEST(ArmTutorialCalcTest, PlayerRevealsThenStopsAtOnce)
	{
		ArmTutorialPlayer player;
		player.Start(MakeClip(), 0.0f);
		player.Step(ArmTutorialPlayer::REVEAL_SECONDS * 0.5f);
		EXPECT_NEAR(0.5f, player.GetView().Reveal, 0.01f);
		player.Stop();
		EXPECT_FALSE(player.GetView().Visible);
		EXPECT_FALSE(player.IsPlaying());
	}

	// 残り 10 秒からは流さない。流している間にボタンを押した腕は、その試合では次から流さない。
	TEST(ArmTutorialCalcTest, RuleStopsNearTimeUpAndAfterPress)
	{
		ArmTutorialRule rule;
		rule.Reset();
		EXPECT_TRUE(rule.CanStart(1, false, 11, false, 2));
		EXPECT_FALSE(rule.CanStart(1, false, ArmTutorialRule::CUTOFF_SECONDS, false, 2));
		rule.RecordPressed(1);
		EXPECT_FALSE(rule.CanStart(1, false, 100, false, 2));
		EXPECT_TRUE(rule.CanStart(2, false, 100, false, 2));
		rule.Reset();
		EXPECT_TRUE(rule.CanStart(1, false, 100, false, 2));
	}

	// 終盤は、試合の始めから数えて上限の回数を流した腕を流さない（最強アームは数えない）。
	TEST(ArmTutorialCalcTest, RuleLimitsLateStartsExceptExempt)
	{
		ArmTutorialRule rule;
		rule.Reset();
		rule.RecordStart(3);
		rule.RecordStart(3);
		EXPECT_TRUE(rule.CanStart(3, false, 100, false, 2));	// 終盤の前は何回でも
		EXPECT_FALSE(rule.CanStart(3, false, 50, true, 2));		// 終盤は3回目を流さない
		EXPECT_TRUE(rule.CanStart(3, false, 50, true, 3));
		EXPECT_FALSE(rule.CanStart(4, false, 50, true, 0));		// 上限 0 なら終盤は流さない
		rule.RecordStart(8);
		rule.RecordStart(8);
		EXPECT_TRUE(rule.CanStart(8, true, 50, true, 2));		// 最強アームは上限を数えない
	}
}

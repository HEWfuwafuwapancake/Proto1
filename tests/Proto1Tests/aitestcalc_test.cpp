// input/aitestcalc.h（AI テストモードの手順を読み、フレームごとの入力に変える）の単体テスト
#include <gtest/gtest.h>
#include "input/aitestcalc.h"

namespace Proto1Tests
{
	static constexpr int VK_ENTER_CODE = 0x0D;
	static constexpr int VK_SPACE_CODE = 0x20;

	// tap は1フレームだけ押し、wait は書いたフレーム数だけ進める。shot はそこでフレームを区切り、後ろの命令は次のフレームから。
	TEST(AiTestCalcTest, Step_ShotSplitsFrameBeforeLaterCommands)
	{
		AiTestCalc calc;
		std::string error;
		ASSERT_TRUE(calc.Load("# タイトルを進める\ntap ENTER\nwait 3\nshot title\ntap J\nquit\n", error)) << error;

		const AI_TEST_FRAME first = calc.Step();
		EXPECT_TRUE(first.Held[VK_ENTER_CODE]);
		EXPECT_TRUE(first.Shots.empty());
		EXPECT_FALSE(first.Quit);
		EXPECT_FALSE(calc.Step().Held[VK_ENTER_CODE]);	// 2フレーム目で離す
		EXPECT_FALSE(calc.Step().Quit);					// wait 3 の3フレーム目

		const AI_TEST_FRAME shot = calc.Step();
		ASSERT_EQ(1u, shot.Shots.size());
		EXPECT_EQ("title", shot.Shots[0]);
		EXPECT_FALSE(shot.Held['J']);	// 後ろの tap J と quit は次のフレーム
		EXPECT_FALSE(shot.Quit);
		const AI_TEST_FRAME next = calc.Step();
		EXPECT_TRUE(next.Held['J']);
		EXPECT_TRUE(next.Quit);
		EXPECT_TRUE(calc.IsFinished());
	}

	// down は up まで押したまま。mouse はそのフレームだけの移動量。手順の終わりでも終わる。
	TEST(AiTestCalcTest, Step_HoldsDownUntilUpAndMouseIsOneFrame)
	{
		AiTestCalc calc;
		std::string error;
		ASSERT_TRUE(calc.Load("down space\nmouse 40 -10\nwait 2\nup SPACE\nwait 1\n", error)) << error;

		const AI_TEST_FRAME first = calc.Step();
		EXPECT_TRUE(first.Held[VK_SPACE_CODE]);
		EXPECT_EQ(40, first.MouseX);
		EXPECT_EQ(-10, first.MouseY);
		const AI_TEST_FRAME second = calc.Step();
		EXPECT_TRUE(second.Held[VK_SPACE_CODE]);
		EXPECT_EQ(0, second.MouseX);
		EXPECT_FALSE(calc.Step().Held[VK_SPACE_CODE]);
		EXPECT_TRUE(calc.Step().Quit);
	}

	// 書き間違いは何行目かを返し、手順を読まない。
	TEST(AiTestCalcTest, Load_ReportsLineOfMistake)
	{
		AiTestCalc calc;
		std::string error;
		EXPECT_FALSE(calc.Load("tap ENTER\n\nwait 0\n", error));
		EXPECT_EQ(0u, error.find("3 行目"));
		EXPECT_FALSE(calc.Load("tap ESC\n", error));		// 終了のキーは書けない
		EXPECT_FALSE(calc.Load("shot ../a\n", error));		// フォルダの外へ書く名前は使えない
		EXPECT_FALSE(calc.Load("jump\n", error));
	}

	// キーの名前は大文字・小文字を区別せず、仮想キーコードになる。
	TEST(AiTestCalcTest, KeyCode_MapsNamesToVirtualKeys)
	{
		EXPECT_EQ('J', AiTestCalc::KeyCode("j"));
		EXPECT_EQ('0', AiTestCalc::KeyCode("0"));
		EXPECT_EQ(0x70, AiTestCalc::KeyCode("F1"));
		EXPECT_EQ(0x7B, AiTestCalc::KeyCode("f12"));
		EXPECT_EQ(0x01, AiTestCalc::KeyCode("LBUTTON"));
		EXPECT_EQ(-1, AiTestCalc::KeyCode("F13"));
		EXPECT_EQ(-1, AiTestCalc::KeyCode("ESC"));
	}
}

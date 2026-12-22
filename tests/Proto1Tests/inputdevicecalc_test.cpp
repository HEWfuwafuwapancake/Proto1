// 画面に出すボタンの絵の機器を決める計算（DirectX なし）
#include <gtest/gtest.h>
#include "input/inputdevicecalc.h"

namespace Proto1Tests
{
	static constexpr float FRAME = 1.0f / 60.0f;
	static constexpr int KEYBOARD = 4;
	static constexpr int PAD = 0;

	// 同じ機器を、指定の秒数だけ毎フレーム入力する。
	static void Hold(InputDeviceCalc& calc, int device, float seconds)
	{
		for (float t = 0.0f; t < seconds; t += FRAME) calc.Step(FRAME, device);
	}

	// 始めてしばらくは、別の機器を使い続けても、準備OKに使った機器のまま。
	TEST(InputDeviceCalcTest, KeepsReadyDeviceWhileLocked)
	{
		InputDeviceCalc calc;
		calc.Reset(KEYBOARD);
		Hold(calc, PAD, InputDeviceCalc::LOCK_SECONDS - 0.5f);
		EXPECT_EQ(KEYBOARD, calc.GetDevice());
	}

	// しばらくたったあとは、別の機器の入力がたまると替わる。一瞬だけの入力では替わらない。
	TEST(InputDeviceCalcTest, SwitchesAfterSustainedInputOnly)
	{
		InputDeviceCalc calc;
		calc.Reset(KEYBOARD);
		Hold(calc, -1, InputDeviceCalc::LOCK_SECONDS);
		Hold(calc, PAD, 0.1f);
		EXPECT_EQ(KEYBOARD, calc.GetDevice());
		Hold(calc, KEYBOARD, 0.1f);	// 今の機器を使うと、たまった分は消える
		Hold(calc, PAD, 0.4f);
		EXPECT_EQ(KEYBOARD, calc.GetDevice());
		Hold(calc, PAD, 0.2f);
		EXPECT_EQ(PAD, calc.GetDevice());
	}
}

#include <gtest/gtest.h>
#include <cmath>
#include "core/letterboxcalc.h"

namespace Proto1Tests
{
	static constexpr float LETTERBOX_EPSILON = 0.001f;

	// 横長のウィンドウは左右に、縦長のウィンドウは上下に、同じ幅の黒い帯ができる。
	TEST(LetterboxCalcTest, Calc_BarsOnLongerSide)
	{
		const LETTERBOX wide = LetterboxCalc(1920.0f, 1000.0f, 1280.0f, 720.0f);
		EXPECT_NEAR(1778.0f, wide.Width, LETTERBOX_EPSILON);
		EXPECT_NEAR(1000.0f, wide.Height, LETTERBOX_EPSILON);
		EXPECT_NEAR(71.0f, wide.OffsetX, LETTERBOX_EPSILON);
		EXPECT_NEAR(0.0f, wide.OffsetY, LETTERBOX_EPSILON);
		const LETTERBOX tall = LetterboxCalc(640.0f, 900.0f, 1280.0f, 720.0f);
		EXPECT_NEAR(640.0f, tall.Width, LETTERBOX_EPSILON);
		EXPECT_NEAR(360.0f, tall.Height, LETTERBOX_EPSILON);
		EXPECT_NEAR(0.0f, tall.OffsetX, LETTERBOX_EPSILON);
		EXPECT_NEAR((900.0f - 360.0f) * 0.5f, tall.OffsetY, LETTERBOX_EPSILON);
	}

	// 画面全体の四角は、帯の内側（クリアする範囲）とぴったり同じ整数のピクセルになる。
	// 1920×1057 は、前は右端の1列だけクリアの色が見えていた大きさ。
	TEST(LetterboxCalcTest, Rect_FullScreenMatchesInside)
	{
		const LETTERBOX box = LetterboxCalc(1920.0f, 1057.0f, 1280.0f, 720.0f);
		const LETTERBOX_RECT full = LetterboxCalcRect(box, 0.0f, 0.0f, 1280.0f, 720.0f);
		EXPECT_NEAR(box.OffsetX, full.Left, LETTERBOX_EPSILON);
		EXPECT_NEAR(box.OffsetY, full.Top, LETTERBOX_EPSILON);
		EXPECT_NEAR(box.OffsetX + box.Width, full.Right, LETTERBOX_EPSILON);
		EXPECT_NEAR(box.OffsetY + box.Height, full.Bottom, LETTERBOX_EPSILON);
		EXPECT_NEAR(full.Right, std::floor(full.Right), LETTERBOX_EPSILON);
		EXPECT_NEAR(full.Left, std::floor(full.Left), LETTERBOX_EPSILON);
	}

	// 分割画面の左右の四角は、すき間も重なりもなくつながる。
	TEST(LetterboxCalcTest, Rect_SplitHalvesShareEdge)
	{
		const LETTERBOX box = LetterboxCalc(1920.0f, 1057.0f, 1280.0f, 720.0f);
		const LETTERBOX_RECT left = LetterboxCalcRect(box, 0.0f, 0.0f, 640.0f, 720.0f);
		const LETTERBOX_RECT right = LetterboxCalcRect(box, 640.0f, 0.0f, 640.0f, 720.0f);
		EXPECT_NEAR(left.Right, right.Left, LETTERBOX_EPSILON);
		EXPECT_NEAR(box.OffsetX + box.Width, right.Right, LETTERBOX_EPSILON);
	}
}

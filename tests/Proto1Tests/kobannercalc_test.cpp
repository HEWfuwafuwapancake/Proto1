#include <gtest/gtest.h>
#include "render/kobannercalc.h"

namespace
{
	constexpr KO_BANNER_PARAMS PARAMS = { 0.2f, 2.0f, 0.5f, 0.4f, 0.3f };
}

// 「KO!」は大きく出て縮み、止まり、KO 数へ小さくなりながら飛んで消える。
TEST(KoBannerCalcTest, PopsHoldsAndFliesToScore)
{
	const KO_BANNER_POSE start = KoBannerCalcPose(0.0f, PARAMS);
	EXPECT_NEAR(2.0f, start.Scale, 1.0e-4f);
	EXPECT_NEAR(0.0f, start.Fly, 1.0e-4f);
	EXPECT_NEAR(1.0f, start.Alpha, 1.0e-4f);

	const KO_BANNER_POSE hold = KoBannerCalcPose(0.4f, PARAMS);
	EXPECT_NEAR(1.0f, hold.Scale, 1.0e-4f);
	EXPECT_NEAR(0.0f, hold.Fly, 1.0e-4f);

	const KO_BANNER_POSE flying = KoBannerCalcPose(0.9f, PARAMS); // 飛び始めて 0.2 秒（半分）
	EXPECT_NEAR(0.25f, flying.Fly, 1.0e-4f);
	EXPECT_NEAR(0.75f, flying.Alpha, 1.0e-4f);
	EXPECT_LT(flying.Scale, 1.0f);

	EXPECT_NEAR(1.1f, KoBannerCalcLife(PARAMS), 1.0e-4f);
	const KO_BANNER_POSE end = KoBannerCalcPose(1.1f, PARAMS);
	EXPECT_NEAR(0.0f, end.Alpha, 1.0e-4f);
	EXPECT_NEAR(1.0f, end.Fly, 1.0e-4f);
}

// お知らせは新しい順に並び、いっぱいなら古いものから消え、時間がたったものも消える。
TEST(KoBannerCalcTest, NoticesKeepNewestAndExpire)
{
	KoNoticeCalc notices;
	for (int i = 0; i < KO_NOTICE_MAX + 1; ++i) {
		notices.Add(i % 4, (i + 1) % 4);
		notices.Update(0.5f, 10.0f);
	}
	ASSERT_EQ(KO_NOTICE_MAX, notices.GetCount());
	EXPECT_EQ(KO_NOTICE_MAX % 4, notices.Get(0).Killer); // いちばん新しい
	EXPECT_NEAR(0.5f, notices.Get(0).Age, 1.0e-4f);
	EXPECT_EQ(1, notices.Get(KO_NOTICE_MAX - 1).Killer); // 最初の1件（Killer 0）は押し出された

	notices.Update(1.0f, 2.0f); // 古い3件は 2 秒に達する
	ASSERT_EQ(1, notices.GetCount());
	EXPECT_EQ(KO_NOTICE_MAX % 4, notices.Get(0).Killer);
}

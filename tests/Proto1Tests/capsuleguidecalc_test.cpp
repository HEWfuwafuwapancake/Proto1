#include <gtest/gtest.h>
#include "physics/capsuleguidecalc.h"
#include <math.h>

// 自分は原点、カメラは後ろ（-Z）に置く。正面（+Z）の矢印は体に隠れる。
class CapsuleGuideCalcTest : public ::testing::Test
{
protected:
	void Put(int index, int type, float x, float y, float z) { m_Items[index] = { { x, y, z }, type, true }; }
	// 濃さが変わりきるまで進める。
	void Run(bool visible = true)
	{
		for (int i = 0; i < 30; ++i) m_Calc.Update({ 0.0f, 0.0f, 0.0f }, { 0.0f, 2.4f, -4.4f }, m_Items, visible, 1.0f / 60.0f);
	}
	const CAPSULE_GUIDE_ARROW* Find(int type) const
	{
		for (int i = 0; i < m_Calc.GetCount(); ++i) {
			if (m_Calc.GetArrow(i).Type == type) return &m_Calc.GetArrow(i);
		}
		return nullptr;
	}
	std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY> m_Items{};
	CapsuleGuideCalc m_Calc;
};

// 近い順に3本まで。向きが重なる遠い方は飛ばし、次に近いものを指す。
TEST_F(CapsuleGuideCalcTest, PicksNearestThreeWithoutOverlap)
{
	Put(0, 0, 5.0f, 0.0f, 0.0f);	// 右。いちばん近い
	Put(1, 1, 7.0f, 0.0f, 1.0f);	// 右とほぼ同じ向き
	Put(2, 2, -8.0f, 0.0f, 0.0f);	// 左
	Put(3, 3, 0.0f, 0.0f, -9.0f);	// 後ろ
	Put(4, 4, -8.0f, 0.0f, 8.0f);	// 左前。4番目
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 3);
	EXPECT_NE(Find(0), nullptr);
	EXPECT_EQ(Find(1), nullptr);
	EXPECT_NE(Find(2), nullptr);
	EXPECT_NE(Find(3), nullptr);
	EXPECT_GT(Find(0)->Nearness, Find(3)->Nearness);
	Run(false);
	EXPECT_EQ(m_Calc.GetCount(), 0);
}

// 遠いものは指さないが、近くに1つもなければいちばん近い1つだけ指す。
TEST_F(CapsuleGuideCalcTest, FarCapsuleIsUsedOnlyWhenNothingIsNear)
{
	Put(0, 0, 25.0f, 0.0f, 0.0f);
	Put(1, 1, -30.0f, 0.0f, 0.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 1);
	EXPECT_NE(Find(0), nullptr);
	Put(2, 2, 0.0f, 0.0f, -6.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 1);
	EXPECT_NE(Find(2), nullptr);
}

// 今指しているカプセルは、少し遠くなっただけでは替わらない。
TEST_F(CapsuleGuideCalcTest, KeepsTargetUntilClearlyFarther)
{
	Put(0, 0, 6.0f, 0.0f, 0.0f);
	Run();
	Put(1, 1, 5.5f, 0.0f, 1.0f);
	Run();
	EXPECT_NE(Find(0), nullptr);
	EXPECT_EQ(Find(1), nullptr);
	Put(1, 1, 4.0f, 0.0f, 1.0f);
	Run();
	EXPECT_EQ(Find(0), nullptr);
	EXPECT_NE(Find(1), nullptr);
}

// 正面の矢印だけを消し、4番目のカプセルを代わりに指さない。
TEST_F(CapsuleGuideCalcTest, HidesOnlyFrontArrow)
{
	Put(0, 0, 0.0f, 0.0f, 5.0f);
	Put(1, 1, 6.0f, 0.0f, 0.0f);
	Put(2, 2, -7.0f, 0.0f, 0.0f);
	Put(3, 3, 0.0f, 0.0f, -8.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 2);
	EXPECT_FLOAT_EQ(Find(1)->Alpha, 1.0f);
	EXPECT_EQ(Find(3), nullptr);
}

// すぐそばにカプセルがあれば全部消す。高台の上のものなら消さない。
TEST_F(CapsuleGuideCalcTest, NearCapsuleHidesAllUnlessHigher)
{
	Put(0, 0, 1.4f, 0.0f, 0.0f);
	Put(1, 1, -7.0f, 0.0f, 0.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 0);
	Put(0, 0, 1.4f, 3.0f, 0.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 2);
}

// カメラの側へ向く矢印は、画面の下へはみ出さないよう先を 1m までにする。
TEST_F(CapsuleGuideCalcTest, ArrowTowardCameraIsShort)
{
	Put(0, 0, 0.0f, 0.0f, -4.0f);
	Put(1, 1, 4.0f, 0.0f, 0.0f);
	Run();
	EXPECT_NEAR(Find(0)->Length, 1.0f, 0.001f);
	EXPECT_GT(Find(1)->Length, 1.7f);
}

// 足元の側から順に光り、最後にどれも光らない間がある。
TEST_F(CapsuleGuideCalcTest, LightsSegmentsInOrder)
{
	EXPECT_EQ(CapsuleGuideCalc::CalcLitSegment(0.05f), 0);
	EXPECT_EQ(CapsuleGuideCalc::CalcLitSegment(0.20f), 1);
	EXPECT_EQ(CapsuleGuideCalc::CalcLitSegment(0.35f), 2);
	EXPECT_EQ(CapsuleGuideCalc::CalcLitSegment(0.50f), -1);
	EXPECT_EQ(CapsuleGuideCalc::CalcLitSegment(0.65f), 0);
}

// 入れ替えの途中も、消えかけの矢印を含めて3本までにする。
TEST_F(CapsuleGuideCalcTest, LimitsArrowsDuringReplacement)
{
	Put(0, 0, 5.0f, 0.0f, 0.0f);
	Put(1, 1, -8.0f, 0.0f, 0.0f);
	Put(2, 2, 0.0f, 0.0f, -9.0f);
	Run();
	ASSERT_EQ(m_Calc.GetCount(), 3);
	Put(3, 3, -4.0f, 0.0f, 4.0f);
	for (int i = 0; i < 30; ++i) {
		m_Calc.Update({}, { 0.0f, 2.4f, -4.4f }, m_Items, true, 1.0f / 60.0f);
		ASSERT_LE(m_Calc.GetCount(), 3);
	}
	EXPECT_EQ(m_Calc.GetCount(), 3);
	EXPECT_EQ(Find(2), nullptr);
	EXPECT_NE(Find(3), nullptr);
}

// 20m の内外は、順位を決めるための 1m の補正を掛ける前に判定する。
TEST_F(CapsuleGuideCalcTest, UsesRealDistanceAtRangeLimit)
{
	Put(0, 0, 20.5f, 0.0f, 0.0f);
	Run();
	ASSERT_NE(Find(0), nullptr);
	Put(1, 1, -20.0f, 0.0f, 0.0f);
	Run();
	EXPECT_EQ(m_Calc.GetCount(), 1);
	EXPECT_EQ(Find(0), nullptr);
	EXPECT_NE(Find(1), nullptr);
}

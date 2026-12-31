#include "render/rigcalc.h"
#include <cstring>
#include <gtest/gtest.h>

// 親と子の2部品・三角形1つ・2コマのクリップを、書き出しツールと同じ並びで作る。
class RigCalcTest : public ::testing::Test
{
protected:
	template<class T>
	void Put(const T& value)
	{
		const auto* p = reinterpret_cast<const unsigned char*>(&value);
		m_Bytes.insert(m_Bytes.end(), p, p + sizeof(T));
	}
	void PutName(const char* name, size_t size)
	{
		std::vector<unsigned char> text(size);
		std::memcpy(text.data(), name, std::strlen(name));
		m_Bytes.insert(m_Bytes.end(), text.begin(), text.end());
	}
	void PutPose(float x, float y)
	{
		for (float value : { x, y, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f }) Put(value);
	}
	void SetUp() override
	{
		PutName("RIG1", 4);
		for (unsigned count : { 2u, 3u, 3u, 1u }) Put(count);
		PutName("Root", 32); Put(-1); PutPose(0.0f, 1.0f);
		PutName("Child", 32); Put(0); PutPose(2.0f, 0.0f);
		for (unsigned i = 0; i < 3; ++i) {
			for (int k = 0; k < 6; ++k) Put(static_cast<float>(i));
			Put(1u);
			for (int k = 0; k < 6; ++k) Put(0.5f);
		}
		for (unsigned index : { 0u, 1u, 2u }) Put(index);
		PutName("tap", 16); Put(2u); Put(10.0f);
		PutPose(0.0f, 1.0f); PutPose(2.0f, 0.0f);
		PutPose(0.0f, 3.0f); PutPose(4.0f, 0.0f);
	}
	std::vector<unsigned char> m_Bytes;
	RIG_DATA m_Rig;
};

// 部品・形・クリップを読み、名前で探せる。
TEST_F(RigCalcTest, ReadsNodesMeshAndClip)
{
	ASSERT_TRUE(RigCalcRead(m_Bytes, m_Rig));
	EXPECT_EQ(m_Rig.Nodes[1].Parent, 0);
	EXPECT_EQ(m_Rig.Vertices[2].Node, 1u);
	EXPECT_EQ(m_Rig.Indices.size(), 3u);
	EXPECT_EQ(RigCalcFindNode(m_Rig, "Child"), 1);
	EXPECT_EQ(RigCalcFindClip(m_Rig, "tap"), 0);
	EXPECT_EQ(RigCalcFindClip(m_Rig, "slam"), -1);
}

// 途中で切れたファイルは読まない。
TEST_F(RigCalcTest, RejectsTruncatedFile)
{
	m_Bytes.pop_back();
	EXPECT_FALSE(RigCalcRead(m_Bytes, m_Rig));
	EXPECT_TRUE(m_Rig.Nodes.empty());
}

// コマの間を補い、子は親といっしょに動く。
TEST_F(RigCalcTest, SamplesBetweenFramesAndComposes)
{
	ASSERT_TRUE(RigCalcRead(m_Bytes, m_Rig));
	const auto globals = RigCalcGlobals(m_Rig, RigCalcSample(m_Rig, 0, 0.05f));
	EXPECT_NEAR(globals[1][3][0], 3.0f, 0.001f);
	EXPECT_NEAR(globals[1][3][1], 2.0f, 0.001f);
	const auto last = RigCalcSample(m_Rig, 0, 9.0f);
	EXPECT_NEAR(last[1].Position.X, 4.0f, 0.001f);
}

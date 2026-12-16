#include <gtest/gtest.h>
#include "audio/toysoundcalc.h"

// 3曲を順番に鳴らし、最後から先頭に戻る。
TEST(ToySoundTest, TitleCycle)
{
	int current = -1;
	for (int expected : { 0, 1, 2, 0 }) {
		current = ToyNextSong(current, 3);
		EXPECT_EQ(expected, current);
	}
}

// 秒が変わらない間は予告を重ねず、再出現と再戦の初回を分ける。
TEST(ToySoundTest, WarningAndRespawn)
{
	ToySpawnCue cue;
	EXPECT_EQ(ToySpawnCue::Silent, cue.Step(66, 60, false));
	EXPECT_EQ(ToySpawnCue::Warning, cue.Step(65, 60, false));
	EXPECT_EQ(ToySpawnCue::Silent, cue.Step(65, 60, false));
	EXPECT_EQ(ToySpawnCue::First, cue.Step(60, 60, true));
	EXPECT_EQ(ToySpawnCue::Silent, cue.Step(60, 60, false));
	EXPECT_EQ(ToySpawnCue::Return, cue.Step(48, 60, true));
	cue = {};
	EXPECT_EQ(ToySpawnCue::Silent, cue.Step(64, 60, false));
	EXPECT_EQ(ToySpawnCue::First, cue.Step(60, 60, true));
}

TEST(ToySoundTest, SimultaneousBeforeStreak)
{
	EXPECT_EQ(ToyKnockout::None, ToyKnockoutCue(0, 3));
	EXPECT_EQ(ToyKnockout::Single, ToyKnockoutCue(1, 1));
	EXPECT_EQ(ToyKnockout::Double, ToyKnockoutCue(1, 2));
	EXPECT_EQ(ToyKnockout::Triple, ToyKnockoutCue(1, 3));
	EXPECT_EQ(ToyKnockout::Multi, ToyKnockoutCue(1, 4));
	EXPECT_EQ(ToyKnockout::Pair, ToyKnockoutCue(2, 4));
	EXPECT_EQ(ToyKnockout::Sweep, ToyKnockoutCue(3, 5));
}

TEST(ToySoundTest, TimeCueOnce)
{
	EXPECT_FALSE(ToyTimeCue(-1, 30, 30));
	EXPECT_TRUE(ToyTimeCue(31, 30, 30));
	EXPECT_FALSE(ToyTimeCue(30, 30, 30));
	EXPECT_FALSE(ToyTimeCue(6, 4, 5));
	EXPECT_TRUE(ToyTimeCue(6, 5, 5));
}

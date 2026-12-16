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

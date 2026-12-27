#include <gtest/gtest.h>
#include "audio/soundslots.h"

TEST(SoundSlotsTest, EffectsReuseOldestAndNeverTakeBackground)
{
	SoundSlots slots;
	const auto playing = [](int) { return false; };
	const int ambient = slots.Start(SoundSlots::AMBIENT);
	const int music = slots.Start(SoundSlots::MUSIC);
	for (int i = 0; i < SoundSlots::EFFECTS; ++i) {
		ASSERT_EQ(i, slots.SelectEffect(playing));
		slots.Start(i);
	}
	EXPECT_EQ(0, slots.SelectEffect(playing));
	slots.Start(0);
	EXPECT_EQ(1, slots.SelectEffect(playing));
	EXPECT_EQ(12, slots.SelectEffect([](int i) { return i == 12; }));
	slots.Release(17);
	EXPECT_EQ(17, slots.SelectEffect(playing));
	EXPECT_EQ(SoundSlots::AMBIENT, slots.Find(ambient));
	EXPECT_EQ(SoundSlots::MUSIC, slots.Find(music));
}

TEST(SoundSlotsTest, StaleHandlesCannotStopReplacement)
{
	SoundSlots slots;
	EXPECT_EQ(-1, slots.Find(-1));
	EXPECT_EQ(-1, slots.Find(0));
	for (int i : { 0, SoundSlots::EFFECTS }) {
		const int old = slots.Start(i);
		EXPECT_EQ(i, slots.Find(old));
		slots.Release(i);
		EXPECT_EQ(-1, slots.Find(old));
		const int current = slots.Start(i);
		EXPECT_EQ(-1, slots.Find(old));
		EXPECT_EQ(i, slots.Find(current));
	}
}

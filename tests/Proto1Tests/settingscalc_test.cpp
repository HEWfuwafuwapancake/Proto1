// オプションの設定を文字にして読み戻す計算（DirectX なし）
#include <gtest/gtest.h>
#include "physics/settingscalc.h"

namespace Proto1Tests
{
	// はじめと違う値を入れた設定
	static OPTION_SETTINGS MakeChanged()
	{
		OPTION_SETTINGS settings;
		settings.Tuning.Levels[TUNING_DAMAGE] = 0;
		settings.Tuning.Levels[TUNING_RING_OUT] = 4;
		settings.LookSensitivityLevel = 6;
		settings.ControlGuide = CONTROL_GUIDE_PAD;
		settings.TutorialLateLimit = 4;
		settings.CalmEffects = true;
		settings.VolumeLevels[SOUND_ITEM_MASTER] = 7;
		settings.VolumeLevels[SOUND_ITEM_MENU] = 3;
		ArmCostCalcSet(settings.ArmCosts, ARM_COST_ROW_HAMMER, ARM_COST_TAP_HIT, 42);
		return settings;
	}

	// 書いた文字を読むと、試合の設定・視点感度・音量・耐久の表がすべて元どおりになる。
	TEST(SettingsCalcTest, FormatThenParseRestoresAllSettings)
	{
		const OPTION_SETTINGS saved = MakeChanged();
		OPTION_SETTINGS loaded;
		SettingsCalcParse(SettingsCalcFormat(saved), loaded);
		EXPECT_TRUE(SettingsCalcEquals(saved, loaded));
		EXPECT_EQ(42, loaded.ArmCosts.Values[ARM_COST_ROW_HAMMER][ARM_COST_TAP_HIT]);
		EXPECT_EQ(3, loaded.VolumeLevels[SOUND_ITEM_MENU]);
		EXPECT_EQ(CONTROL_GUIDE_PAD, loaded.ControlGuide);
		EXPECT_EQ(4, loaded.TutorialLateLimit);
		EXPECT_TRUE(loaded.CalmEffects);
		EXPECT_EQ(4, loaded.Tuning.Levels[TUNING_RING_OUT]);
	}

	// 書いていない項目・知らない名前・範囲外の段・数でない値は読み飛ばし、元の値を残す（Windows の改行でも読める）。
	TEST(SettingsCalcTest, ParseKeepsCurrentValuesForMissingOrBadLines)
	{
		OPTION_SETTINGS settings = MakeChanged();
		SettingsCalcParse("volume.0=2\r\nunknown=5\r\ntuning.0=999\r\nlook=abc\r\n", settings);
		EXPECT_EQ(2, settings.VolumeLevels[SOUND_ITEM_MASTER]);
		EXPECT_EQ(TuningCalcDefault().Levels[0], settings.Tuning.Levels[0]);
		EXPECT_EQ(6, settings.LookSensitivityLevel);
		EXPECT_EQ(3, settings.VolumeLevels[SOUND_ITEM_MENU]);
	}

	// 前の既定（look=3）で保存された視点感度は読まずに新しい既定を残し、手で変えた段は読む。
	TEST(SettingsCalcTest, PreviousDefaultLookLevelMigrates)
	{
		OPTION_SETTINGS settings;
		settings.LookSensitivityLevel = 5;
		SettingsCalcParse("look=3\n", settings);
		EXPECT_EQ(5, settings.LookSensitivityLevel);
		SettingsCalcParse("look=7\n", settings);
		EXPECT_EQ(7, settings.LookSensitivityLevel);
	}

	// 自分で選んで保存した値は、前の既定値と同じ（視点感度 × 1.0・腕の減る量）でも、次に読んだときに残る。
	TEST(SettingsCalcTest, SavedValuesEqualToPreviousDefaultsSurvive)
	{
		OPTION_SETTINGS saved;
		saved.LookSensitivityLevel = 3;
		ArmCostCalcSet(saved.ArmCosts, ARM_COST_ROW_HAMMER, ARM_COST_TAP_HIT, 50);
		ArmCostCalcSet(saved.ArmCosts, ARM_COST_ROW_LASER, ARM_COST_TAP_MISS, 4);
		OPTION_SETTINGS loaded;
		loaded.LookSensitivityLevel = 5;
		SettingsCalcParse(SettingsCalcFormat(saved), loaded);
		EXPECT_EQ(3, loaded.LookSensitivityLevel);
		EXPECT_EQ(50, loaded.ArmCosts.Values[ARM_COST_ROW_HAMMER][ARM_COST_TAP_HIT]);
		EXPECT_EQ(4, loaded.ArmCosts.Values[ARM_COST_ROW_LASER][ARM_COST_TAP_MISS]);
	}

	// 2026-12-07 より前の既定値のまま保存された欄は新しい既定値になり、手で変えた欄は残る。
	TEST(SettingsCalcTest, PreviousDefaultCostsMigrate)
	{
		OPTION_SETTINGS settings;
		SettingsCalcParse("armcost.1.0=50\narmcost.4.3=40\narmcost.0.1=12\n", settings);
		EXPECT_EQ(25, settings.ArmCosts.Values[ARM_COST_ROW_HAMMER][ARM_COST_TAP_HIT]);
		EXPECT_EQ(16, settings.ArmCosts.Values[ARM_COST_ROW_KATANA][ARM_COST_HOLD_MISS]);
		EXPECT_EQ(12, settings.ArmCosts.Values[ARM_COST_ROW_TENTACLE][ARM_COST_TAP_MISS]);
	}

	// レーザーの弱外れを前の既定値（4）のまま保存していたら、新しい既定値（17）になる。
	TEST(SettingsCalcTest, PreviousLaserTapMissMigrates)
	{
		OPTION_SETTINGS settings;
		SettingsCalcParse("armcost.3.1=4\n", settings);
		EXPECT_EQ(17, settings.ArmCosts.Values[ARM_COST_ROW_LASER][ARM_COST_TAP_MISS]);
	}

	// 槍の旧既定値を新しい既定値へ移し、ほかの設定と手で調整した値を残す。
	TEST(SettingsCalcTest, OldSpearDefaultMigratesAndCustomCostsSurvive)
	{
		OPTION_SETTINGS legacy;
		SettingsCalcParse("armcost.6.0=34\narmcost.6.3=25\narmcost.6.2=46\n", legacy);
		EXPECT_EQ(24, legacy.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_TAP_HIT]);
		EXPECT_EQ(12, legacy.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_HOLD_MISS]);
		EXPECT_EQ(46, legacy.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_HOLD_HIT]);

		OPTION_SETTINGS customized;
		SettingsCalcParse("armcost.6.0=29\narmcost.6.3=27\n", customized);
		EXPECT_EQ(29, customized.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_TAP_HIT]);
		EXPECT_EQ(27, customized.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_HOLD_MISS]);
		ArmCostCalcSet(customized.ArmCosts, ARM_COST_ROW_SPEAR, ARM_COST_HOLD_MISS, 25);
		ArmCostCalcSet(customized.ArmCosts, ARM_COST_ROW_SPEAR, ARM_COST_TAP_HIT, 34);

		OPTION_SETTINGS reloaded;
		SettingsCalcParse(SettingsCalcFormat(customized), reloaded);
		EXPECT_EQ(34, reloaded.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_TAP_HIT]);
		EXPECT_EQ(25, reloaded.ArmCosts.Values[ARM_COST_ROW_SPEAR][ARM_COST_HOLD_MISS]);
	}

	// 1つでも違えば「同じではない」（保存していない変更があると分かる）。
	TEST(SettingsCalcTest, EqualsDetectsAnyChange)
	{
		const OPTION_SETTINGS a = MakeChanged();
		OPTION_SETTINGS b = a;
		EXPECT_TRUE(SettingsCalcEquals(a, b));
		b.VolumeLevels[SOUND_ITEM_BATTLE] = 1;
		EXPECT_FALSE(SettingsCalcEquals(a, b));
	}
}

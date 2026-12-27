#include "physics/settingscalc.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
	constexpr char VERSION_KEY[] = "version";
	constexpr int SETTINGS_VERSION = 1; // ファイルの版。版のない古いファイルだけ、前の既定値を新しい既定値に移す（版があれば、前の既定値と同じ値も自分で選んだ値として読む）。
	constexpr char SPEAR_DIVE_MISS_KEY[] = "armcost.spear_dive_miss";
	constexpr char SPEAR_THRUST_HIT_KEY[] = "armcost.spear_thrust_hit";
	constexpr int OLD_SPEAR_THROW_MISS = 25;
	constexpr int OLD_SPEAR_THRUST_HIT = 34;
	constexpr int PREVIOUS_LASER_TAP_MISS = 4; // 2026-12-11 にレーザーの弱外れを 17 へ上げる前の既定値。保存されたこの値は新しい既定値に移す。
	constexpr int PREVIOUS_DEFAULT_LOOK_LEVEL = 3; // 2026-12-07 に視点感度の既定（× 1.0 の段）を × 1.5 の段へ上げる前の値。版のないファイルのこの値は読まず、新しい既定を使う。
	// 2026-12-07 に既定値を変える前の表（保存されたファイルには既定値も書かれているので、この値のままの欄は新しい既定値に移す）。
	constexpr int PREVIOUS_DEFAULT_COSTS[ARM_COST_ROW_COUNT][ARM_COST_ITEM_COUNT] = {
		{ 34, 15, 50, 25 }, // 触手
		{ 50, 25, 50, 30 }, // ハンマー
		{ 34, 15, 50, 25 }, // ナックル
		{ 10, 10, 50, 40 }, // レーザー
		{ 34, 15, 50, 40 }, // 刀
		{ 34, 15, 50, 25 }, // モーニングスター
		{ 24, 15, 50, 30 }, // 槍
		{ -1, -1, -1, -1 }, // ミサイル
	};

	// 保存された減る量を表へ書く。版のないファイルで前の既定値のままなら書かず、新しい既定値を使う。
	void ApplyCost(OPTION_SETTINGS& settings, int row, int item, int value, bool migrate)
	{
		if (migrate && value == PREVIOUS_DEFAULT_COSTS[row][item]) return;
		if (migrate && row == ARM_COST_ROW_LASER && item == ARM_COST_TAP_MISS && value == PREVIOUS_LASER_TAP_MISS) return;
		ArmCostCalcSet(settings.ArmCosts, row, item, value);
	}
	// 「名前=値」の値を整数として読む（数でなければ false）。
	bool ReadInt(const std::string& value, int& out)
	{
		if (value.empty()) return false;
		char* end = nullptr;
		const long number = std::strtol(value.c_str(), &end, 10);
		if (end == value.c_str() || *end != '\0') return false;
		out = static_cast<int>(number);
		return true;
	}

	// 「前置き番号」「前置き番号.残り」の番号を読む（前置きが違う・番号が範囲外なら -1）。rest に残りを返す。
	int ReadIndex(const std::string& key, const char* prefix, int count, std::string& rest)
	{
		const size_t length = std::strlen(prefix);
		if (key.compare(0, length, prefix) != 0) return -1;
		const size_t dot = key.find('.', length);
		int index = 0;
		if (!ReadInt(key.substr(length, dot == std::string::npos ? std::string::npos : dot - length), index)) return -1;
		rest = dot == std::string::npos ? "" : key.substr(dot + 1);
		return index >= 0 && index < count ? index : -1;
	}

	// 1行の「名前=値」を設定に上書きする（migrate が true：前の既定値は読まずに新しい既定値を使う、false：書いてある値をそのまま使う）。
	void ApplyLine(const std::string& key, int value, OPTION_SETTINGS& settings, bool migrate)
	{
		std::string rest;
		if (key == "look") {
			if (!migrate || value != PREVIOUS_DEFAULT_LOOK_LEVEL) settings.LookSensitivityLevel = value;
			return;
		}
		if (key == "guide") {
			if (value >= 0 && value < CONTROL_GUIDE_COUNT) settings.ControlGuide = static_cast<CONTROL_GUIDE>(value);
			return;
		}
		if (key == "tutorial_late") {
			if (value >= 0 && value <= ArmTutorialRule::LATE_LIMIT_MAX) settings.TutorialLateLimit = value;
			return;
		}
		if (key == "calm") {
			if (value == 0 || value == 1) settings.CalmEffects = value == 1;
			return;
		}
		int index = ReadIndex(key, "tuning.", TUNING_ITEM_COUNT, rest);
		if (index >= 0 && rest.empty()) {
			if (value >= 0 && value < TuningCalcLevelCount(static_cast<TUNING_ITEM>(index))) settings.Tuning.Levels[index] = static_cast<uint8_t>(value);
			return;
		}
		index = ReadIndex(key, "volume.", SETTINGS_VOLUME_COUNT, rest);
		if (index >= 0 && rest.empty()) {
			settings.VolumeLevels[index] = value;
			return;
		}
		if (key == SPEAR_DIVE_MISS_KEY) {
			ApplyCost(settings, ARM_COST_ROW_SPEAR, ARM_COST_HOLD_MISS, value, migrate);
			return;
		}
		if (key == SPEAR_THRUST_HIT_KEY) {
			ApplyCost(settings, ARM_COST_ROW_SPEAR, ARM_COST_TAP_HIT, value, migrate);
			return;
		}
		const int row = ReadIndex(key, "armcost.", ARM_COST_ROW_COUNT, rest);
		int item = 0;
		if (row < 0 || !ReadInt(rest, item) || item < 0 || item >= ARM_COST_ITEM_COUNT) return;
		// 旧ファイルは既定値も保存する。旧版の槍の既定値だけ、新しい既定値に移す。
		if (row == ARM_COST_ROW_SPEAR && item == ARM_COST_HOLD_MISS && value == OLD_SPEAR_THROW_MISS) return;
		if (row == ARM_COST_ROW_SPEAR && item == ARM_COST_TAP_HIT && value == OLD_SPEAR_THRUST_HIT) return;
		ApplyCost(settings, row, item, value, migrate);
	}
}

std::string SettingsCalcFormat(const OPTION_SETTINGS& settings)
{
	std::string text = "# BRACHION FIGHT options (written by the game)\n";
	char line[64];
	// 版は、ほかの項目より先に読めるように先頭に書く。
	sprintf_s(line, "%s=%d\n", VERSION_KEY, SETTINGS_VERSION);
	text += line;
	for (int i = 0; i < TUNING_ITEM_COUNT; ++i) {
		sprintf_s(line, "tuning.%d=%d\n", i, settings.Tuning.Levels[i]);
		text += line;
	}
	sprintf_s(line, "look=%d\n", settings.LookSensitivityLevel);
	text += line;
	sprintf_s(line, "guide=%d\n", static_cast<int>(settings.ControlGuide));
	text += line;
	sprintf_s(line, "tutorial_late=%d\n", settings.TutorialLateLimit);
	text += line;
	sprintf_s(line, "calm=%d\n", settings.CalmEffects ? 1 : 0);
	text += line;
	for (int i = 0; i < SETTINGS_VOLUME_COUNT; ++i) {
		sprintf_s(line, "volume.%d=%d\n", i, settings.VolumeLevels[i]);
		text += line;
	}
	for (int row = 0; row < ARM_COST_ROW_COUNT; ++row) {
		for (int item = 0; item < ARM_COST_ITEM_COUNT; ++item) {
			if (!ArmCostCalcIsUsed(row, item)) continue;
			const int value = settings.ArmCosts.Values[row][item];
			if (row == ARM_COST_ROW_SPEAR && item == ARM_COST_HOLD_MISS) sprintf_s(line, "%s=%d\n", SPEAR_DIVE_MISS_KEY, value);
			else if (row == ARM_COST_ROW_SPEAR && item == ARM_COST_TAP_HIT) sprintf_s(line, "%s=%d\n", SPEAR_THRUST_HIT_KEY, value);
			else sprintf_s(line, "armcost.%d.%d=%d\n", row, item, value);
			text += line;
		}
	}
	return text;
}

void SettingsCalcParse(const std::string& text, OPTION_SETTINGS& settings)
{
	bool migrate = true;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos) end = text.size();
		std::string line = text.substr(start, end - start);
		start = end + 1;
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.empty() || line[0] == '#') continue;
		const size_t equal = line.find('=');
		int value = 0;
		if (equal == std::string::npos || !ReadInt(line.substr(equal + 1), value)) continue;
		const std::string key = line.substr(0, equal);
		if (key == VERSION_KEY) migrate = value < SETTINGS_VERSION;
		else ApplyLine(key, value, settings, migrate);
	}
}

bool SettingsCalcEquals(const OPTION_SETTINGS& a, const OPTION_SETTINGS& b)
{
	if (a.Tuning.Levels != b.Tuning.Levels || a.LookSensitivityLevel != b.LookSensitivityLevel
		|| a.ControlGuide != b.ControlGuide || a.TutorialLateLimit != b.TutorialLateLimit || a.CalmEffects != b.CalmEffects) return false;
	for (int i = 0; i < SETTINGS_VOLUME_COUNT; ++i) {
		if (a.VolumeLevels[i] != b.VolumeLevels[i]) return false;
	}
	return std::memcmp(a.ArmCosts.Values, b.ArmCosts.Values, sizeof(a.ArmCosts.Values)) == 0;
}

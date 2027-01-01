#include "game/character.h"

// 調整用の値（肩は足元を基準にしたゲーム内の長さ）
static constexpr CHARACTER_DATA MEKAGIRL_DATA = { "ミオ", { "assets/models/mekagirl_idle.fbx", "assets/models/mekagirl_run.fbx",
		"assets/models/mekagirl_armL_forward.fbx", "assets/models/mekagirl_armR_forward.fbx",
		"assets/models/mekagirl_run_back.fbx", "assets/models/mekagirl_jump.fbx",
		"assets/models/mekagirl_fall.fbx", "assets/models/mekagirl_land.fbx",
		"assets/models/mekagirl_atk_katana_iai_l.fbx", "assets/models/mekagirl_atk_katana_iai_r.fbx",
		"assets/models/mekagirl_atk_katana_assault_l.fbx", "assets/models/mekagirl_atk_katana_assault_r.fbx",
		"assets/models/mekagirl_atk_hammer_tap_l.fbx", "assets/models/mekagirl_atk_hammer_tap_r.fbx",
		"assets/models/mekagirl_atk_hammer_slam_l.fbx", "assets/models/mekagirl_atk_hammer_slam_r.fbx",
		"assets/models/mekagirl_atk_gunlance_shot_l.fbx", "assets/models/mekagirl_atk_gunlance_shot_r.fbx",
		"assets/models/mekagirl_atk_gunlance_rush_l.fbx", "assets/models/mekagirl_atk_gunlance_rush_r.fbx",
		"assets/models/mekagirl_atk_knuckle_punch_l.fbx", "assets/models/mekagirl_atk_knuckle_punch_r.fbx",
		"assets/models/mekagirl_atk_knuckle_rush_l.fbx", "assets/models/mekagirl_atk_knuckle_rush_r.fbx",
		"assets/models/mekagirl_atk_gunlance_impale_l.fbx", "assets/models/mekagirl_atk_gunlance_impale_r.fbx",
		"assets/models/mekagirl_atk_tentacle_reach_l.fbx", "assets/models/mekagirl_atk_tentacle_reach_r.fbx",
		"assets/models/mekagirl_atk_tentacle_throw_l.fbx", "assets/models/mekagirl_atk_tentacle_throw_r.fbx",
		"assets/models/mekagirl_atk_tentacle_spin_l.fbx", "assets/models/mekagirl_atk_tentacle_spin_r.fbx",
		"assets/models/mekagirl_atk_hammer_hop_l.fbx", "assets/models/mekagirl_atk_hammer_hop_r.fbx",
		"assets/models/mekagirl_atk_knuckle_airrush_l.fbx", "assets/models/mekagirl_atk_knuckle_airrush_r.fbx",
		"assets/models/mekagirl_atk_knuckle_hook_l.fbx", "assets/models/mekagirl_atk_knuckle_hook_r.fbx",
		"assets/models/mekagirl_atk_knuckle_upper_l.fbx", "assets/models/mekagirl_atk_knuckle_upper_r.fbx",
		"assets/models/mekagirl_atk_katana_return_l.fbx", "assets/models/mekagirl_atk_katana_return_r.fbx",
		"assets/models/mekagirl_atk_katana_pierce_l.fbx", "assets/models/mekagirl_atk_katana_pierce_r.fbx",
		"assets/models/mekagirl_atk_hammer_swing_a_l.fbx", "assets/models/mekagirl_atk_hammer_swing_a_r.fbx",
		"assets/models/mekagirl_atk_hammer_swing_b_l.fbx", "assets/models/mekagirl_atk_hammer_swing_b_r.fbx",
		"assets/models/mekagirl_atk_tentacle_slam_l.fbx", "assets/models/mekagirl_atk_tentacle_slam_r.fbx",
		"assets/models/mekagirl_atk_strong_tap_l.fbx", "assets/models/mekagirl_atk_strong_tap_r.fbx",
		"assets/models/mekagirl_atk_strong_air_l.fbx", "assets/models/mekagirl_atk_strong_air_r.fbx",
		"assets/models/mekagirl_atk_strong_charge_l.fbx", "assets/models/mekagirl_atk_strong_charge_r.fbx",
		"assets/models/mekagirl_atk_strong_slam_l.fbx", "assets/models/mekagirl_atk_strong_slam_r.fbx",
		"assets/models/mekagirl_hit_flinch.fbx", "assets/models/mekagirl_hit_launched.fbx",
		"assets/models/mekagirl_hit_stun.fbx", "assets/models/mekagirl_hit_held.fbx",
		"assets/models/mekagirl_dash.fbx", "assets/models/mekagirl_air_dash.fbx",
		"assets/models/mekagirl_side_dash_l.fbx", "assets/models/mekagirl_side_dash_r.fbx" },
		{ "spine_01", { "spine_01", "spine_02", "chest" }, { "upperarm_l", "upperarm_r" } },
		110.76f, 0.0f, XM_PI, { 0.22f, 1.28f, 0.0f },
		{ { { "upperarm_l", "lowerarm_l", "hand_l", "hand_end_l" }, { "upperarm_r", "lowerarm_r", "hand_r", "hand_end_r" } } },
		0.6f, 0.08f, 1.0f };

// ノヴァだけの最強アームの動き（StrongTapLeft から StrongSlamRight の順）
static constexpr const char* NOVA_STRONG_CLIPS[] = {
	"assets/models/rg123_atk_strong_tap_l.fbx", "assets/models/rg123_atk_strong_tap_r.fbx",
	"assets/models/rg123_atk_strong_air_l.fbx", "assets/models/rg123_atk_strong_air_r.fbx",
	"assets/models/rg123_atk_strong_charge_l.fbx", "assets/models/rg123_atk_strong_charge_r.fbx",
	"assets/models/rg123_atk_strong_slam_l.fbx", "assets/models/rg123_atk_strong_slam_r.fbx",
};

// RG のモデルは Maya で共通の骨にスキンを移している。体・待機・最強アーム以外は同じ動きを使う。
static CHARACTER_DATA MakeRG(const char* name, const char* idle, float outward)
{
	CHARACTER_DATA data = MEKAGIRL_DATA;
	data.Name = name;
	data.Paths[0] = idle;
	for (size_t i = 0; i < sizeof(NOVA_STRONG_CLIPS) / sizeof(NOVA_STRONG_CLIPS[0]); ++i) {
		data.Paths[static_cast<size_t>(SKINNED_CLIP::StrongTapLeft) + i] = NOVA_STRONG_CLIPS[i];
	}
	data.ArmOutward = outward;
	return data;
}

static const CHARACTER_DATA CHARACTERS[CHARACTER_COUNT] = {
	MEKAGIRL_DATA,
	{ "ガンテツ", { "assets/models/gotsurobo_idle.fbx", "assets/models/gotsurobo_run.fbx",
		"assets/models/gotsurobo_armL_forward.fbx", "assets/models/gotsurobo_armR_forward.fbx",
		"assets/models/gotsurobo_run_back.fbx", "assets/models/gotsurobo_jump.fbx",
		"assets/models/gotsurobo_fall.fbx", "assets/models/gotsurobo_land.fbx",
		"assets/models/gotsurobo_atk_katana_iai_l.fbx", "assets/models/gotsurobo_atk_katana_iai_r.fbx",
		"assets/models/gotsurobo_atk_katana_assault_l.fbx", "assets/models/gotsurobo_atk_katana_assault_r.fbx",
		"assets/models/gotsurobo_atk_hammer_tap_l.fbx", "assets/models/gotsurobo_atk_hammer_tap_r.fbx",
		"assets/models/gotsurobo_atk_hammer_slam_l.fbx", "assets/models/gotsurobo_atk_hammer_slam_r.fbx",
		"assets/models/gotsurobo_atk_gunlance_shot_l.fbx", "assets/models/gotsurobo_atk_gunlance_shot_r.fbx",
		"assets/models/gotsurobo_atk_gunlance_rush_l.fbx", "assets/models/gotsurobo_atk_gunlance_rush_r.fbx",
		"assets/models/gotsurobo_atk_knuckle_punch_l.fbx", "assets/models/gotsurobo_atk_knuckle_punch_r.fbx",
		"assets/models/gotsurobo_atk_knuckle_rush_l.fbx", "assets/models/gotsurobo_atk_knuckle_rush_r.fbx",
		"assets/models/gotsurobo_atk_gunlance_impale_l.fbx", "assets/models/gotsurobo_atk_gunlance_impale_r.fbx",
		"assets/models/gotsurobo_atk_tentacle_reach_l.fbx", "assets/models/gotsurobo_atk_tentacle_reach_r.fbx",
		"assets/models/gotsurobo_atk_tentacle_throw_l.fbx", "assets/models/gotsurobo_atk_tentacle_throw_r.fbx",
		"assets/models/gotsurobo_atk_tentacle_spin_l.fbx", "assets/models/gotsurobo_atk_tentacle_spin_r.fbx",
		"assets/models/gotsurobo_atk_hammer_hop_l.fbx", "assets/models/gotsurobo_atk_hammer_hop_r.fbx",
		"assets/models/gotsurobo_atk_knuckle_airrush_l.fbx", "assets/models/gotsurobo_atk_knuckle_airrush_r.fbx",
		"assets/models/gotsurobo_atk_knuckle_hook_l.fbx", "assets/models/gotsurobo_atk_knuckle_hook_r.fbx",
		"assets/models/gotsurobo_atk_knuckle_upper_l.fbx", "assets/models/gotsurobo_atk_knuckle_upper_r.fbx",
		"assets/models/gotsurobo_atk_katana_return_l.fbx", "assets/models/gotsurobo_atk_katana_return_r.fbx",
		"assets/models/gotsurobo_atk_katana_pierce_l.fbx", "assets/models/gotsurobo_atk_katana_pierce_r.fbx",
		"assets/models/gotsurobo_atk_hammer_swing_a_l.fbx", "assets/models/gotsurobo_atk_hammer_swing_a_r.fbx",
		"assets/models/gotsurobo_atk_hammer_swing_b_l.fbx", "assets/models/gotsurobo_atk_hammer_swing_b_r.fbx",
		"assets/models/gotsurobo_atk_tentacle_slam_l.fbx", "assets/models/gotsurobo_atk_tentacle_slam_r.fbx",
		"assets/models/gotsurobo_atk_strong_tap_l.fbx", "assets/models/gotsurobo_atk_strong_tap_r.fbx",
		"assets/models/gotsurobo_atk_strong_air_l.fbx", "assets/models/gotsurobo_atk_strong_air_r.fbx",
		"assets/models/gotsurobo_atk_strong_charge_l.fbx", "assets/models/gotsurobo_atk_strong_charge_r.fbx",
		"assets/models/gotsurobo_atk_strong_slam_l.fbx", "assets/models/gotsurobo_atk_strong_slam_r.fbx",
		"assets/models/gotsurobo_hit_flinch.fbx", "assets/models/gotsurobo_hit_launched.fbx",
		"assets/models/gotsurobo_hit_stun.fbx", "assets/models/gotsurobo_hit_held.fbx",
		"assets/models/gotsurobo_dash.fbx", "assets/models/gotsurobo_air_dash.fbx",
		"assets/models/gotsurobo_side_dash_l.fbx", "assets/models/gotsurobo_side_dash_r.fbx" },
		{ "JNT_spine_01", { "JNT_spine_01", "JNT_spine_02", "JNT_chest" }, { "JNT_upperarm_l", "JNT_upperarm_r" } },
		112.8f, 0.0f, XM_PI, { 0.27f, 1.45f, 0.0f },
		{ { { "JNT_upperarm_l", "JNT_lowerarm_l", "JNT_hand_l", "JNT_hand_end_l" }, { "JNT_upperarm_r", "JNT_lowerarm_r", "JNT_hand_r", "JNT_hand_end_r" } } },
		0.8f, -0.04f, 1.15f }, // 体は一回り大きく、触腕も MekaGirl より太い。付け根は肩の飾りではなく、胴との間の関節
	MakeRG("ノヴァ", "assets/models/rg123_idle.fbx", 0.21f),
};

const CHARACTER_DATA& CHARACTER_DATA::Get(CHARACTER_TYPE character)
{
	return CHARACTERS[character];
}

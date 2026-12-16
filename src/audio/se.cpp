#include "audio/se.h"

#include <random>
#include <cstdio>
#include "audio/toysoundcalc.h"
#include "audio/sound.h"

namespace
{
	static constexpr int MAX_VARIANTS = 11;
	struct SE_ENTRY
	{
		SE_ID Id;
		const char* Name;
		float Volume;
		int Count;
	};
	static constexpr int VOLUME_STEPS = 10;
	static constexpr int VOLUME_DEFAULT_LEVEL = VOLUME_STEPS;

	// 名前と同じ WAV。2つ目からは _v2、_v3 ... を付ける。
#define TOY(id, volume, count) { id, #id, volume, count }
	constexpr SE_ENTRY SE_TABLE[] = {
		TOY(SE_MENU_CURSOR, 0.6f, 1),
		TOY(SE_MENU_DECIDE, 0.80f, 1),
		TOY(SE_MENU_BACK, 0.8f, 1),
		TOY(SE_ARM_BREAK, 1.0f, 5),
		TOY(SE_ARM_HOLD, 0.6f, 1),
		TOY(SE_ARM_GUARD, 0.9f, 1),
		TOY(SE_TENTACLE_EXTEND, 0.7f, 1),
		TOY(SE_TENTACLE_SWING, 0.8f, 3),
		TOY(SE_TENTACLE_SWING_HIT, 0.9f, 3),
		TOY(SE_TENTACLE_SLAM, 1.0f, 1),
		TOY(SE_HAMMER_TAP, 0.75f, 1),
		TOY(SE_HAMMER_HOLD, 1.25f, 1),
		TOY(SE_KNUCKLE_TAP, 0.7f, 3),
		TOY(SE_KNUCKLE_MISS, 0.7f, 1),
		TOY(SE_KNUCKLE_HOLD, 1.25f, 1),
		TOY(SE_KATANA_HIT, 0.9f, 1),
		TOY(SE_KATANA_HIT2, 0.9f, 1),
		TOY(SE_KATANA_MISS, 0.7f, 1),
		TOY(SE_KATANA_DASH, 0.9f, 1),
		TOY(SE_LASER_SHOT, 0.8f, 1),
		TOY(SE_LASER_CHARGE, 0.7f, 1),
		TOY(SE_LASER_CANNON, 1.5f, 1),
		TOY(SE_SPEAR_THROW, 0.8f, 1),
		TOY(SE_SPEAR_STAB, 1.0f, 1),
		TOY(SE_SPEAR_PULL, 0.8f, 1),
		TOY(SE_FLAIL_SPIN, 0.7f, 1),
		TOY(SE_FLAIL_HIT, 1.0f, 1),
		TOY(SE_FLAIL_CHAIN, 0.65f, 1),
		TOY(SE_MISSILE_LOCK, 0.7f, 1),
		TOY(SE_MISSILE_FIRE, 0.8f, 1),
		TOY(SE_MISSILE_EXPLODE, 1.0f, 1),
		TOY(SE_MENU_GAME_START, 0.80f, 1),
		TOY(SE_MENU_JOIN, 0.70f, 1),
		TOY(SE_MENU_ALL_READY, 0.80f, 1),
		TOY(SE_MENU_MAP_DECIDED, 0.80f, 1),
		TOY(SE_MENU_CHARACTER, 0.60f, 1),
		TOY(SE_MENU_MAP, 0.60f, 1),
		TOY(SE_MENU_PAUSE_OPEN, 0.70f, 1),
		TOY(SE_MENU_PAUSE_CLOSE, 0.70f, 1),
		TOY(SE_MENU_EDGE, 0.60f, 1),
		TOY(SE_MENU_SAVED, 0.70f, 1),
		TOY(SE_MENU_IP_TYPE, 0.50f, 1),
		TOY(SE_MENU_IP_DELETE, 0.50f, 1),
		TOY(SE_RESULT_RANK, 0.80f, 1),
		TOY(SE_ONLINE_CONNECTED, 0.80f, 1),
		TOY(SE_ONLINE_JOINED, 0.70f, 1),
		TOY(SE_ONLINE_FAILED, 0.80f, 1),
		TOY(SE_ONLINE_LOST, 0.80f, 1),
		TOY(SE_MATCH_GO, 0.90f, 1),
		TOY(SE_MATCH_TIME_WARN, 0.60f, 1),
		TOY(SE_MATCH_TIME_UP, 0.90f, 1),
		TOY(SE_MATCH_SCORE, 0.80f, 1),
		TOY(SE_MATCH_LOSE, 0.80f, 1),
		TOY(SE_MOVE_JUMP, 0.45f, 3),
		TOY(SE_MOVE_AIR_JUMP, 0.50f, 1),
		TOY(SE_MOVE_LAND, 0.50f, 3),
		TOY(SE_MOVE_LAND_HEAVY, 0.70f, 3),
		TOY(SE_MOVE_DASH, 0.50f, 1),
		TOY(SE_MOVE_STEP, 0.30f, 5),
		TOY(SE_MOVE_RECOVER, 0.60f, 1),
		TOY(SE_MOVE_RESPAWN, 0.80f, 1),
		TOY(SE_MOVE_LIFT_START, 0.60f, 1),
		TOY(SE_MOVE_LIFT_ARRIVE, 0.70f, 1),
		TOY(SE_MOVE_PLATFORM_PASS, 0.40f, 1),
		TOY(SE_HIT_LIGHT, 0.60f, 5),
		TOY(SE_HIT_MEDIUM, 0.70f, 3),
		TOY(SE_HIT_HEAVY, 0.85f, 3),
		TOY(SE_HIT_FINISH, 0.90f, 3),
		TOY(SE_HIT_LAUNCH, 0.50f, 3),
		TOY(SE_HIT_WALL, 0.80f, 3),
		TOY(SE_OUT_WALL, 0.90f, 1),
		TOY(SE_OUT_FALL, 0.80f, 1),
		TOY(SE_GRABBED, 0.70f, 1),
		TOY(SE_ESCAPED, 0.70f, 1),
		TOY(SE_STUN_ON, 0.70f, 1),
		TOY(SE_STUN_OFF, 0.60f, 1),
		TOY(SE_BURN_LOOP, 0.40f, 1),
		TOY(SE_BURN_OFF, 0.60f, 1),
		TOY(SE_INVINCIBLE_END, 0.50f, 1),
		TOY(SE_PERCENT_DANGER, 0.60f, 1),
		TOY(SE_LOCK_ON, 0.60f, 1),
		TOY(SE_LOCK_OFF, 0.50f, 1),
		TOY(SE_LOCK_CHANGE, 0.50f, 1),
		TOY(SE_CAMERA_MODE, 0.50f, 1),
		TOY(SE_CAPSULE_APPEAR, 0.60f, 1),
		TOY(SE_CAPSULE_PICK, 0.80f, 3),
		TOY(SE_ARM_LOW, 0.60f, 1),
		TOY(SE_ARM_BARE, 0.70f, 1),
		TOY(SE_ARM_CHARGED, 0.60f, 1),
		TOY(SE_TENTACLE_REACH, 0.70f, 1),
		TOY(SE_TENTACLE_GRAB, 0.80f, 1),
		TOY(SE_TENTACLE_THROW, 0.80f, 1),
		TOY(SE_TENTACLE_SPIN, 0.70f, 1),
		TOY(SE_TENTACLE_EMPTY, 0.50f, 1),
		TOY(SE_TENTACLE_SQUEEZE, 0.55f, 1),
		TOY(SE_HAMMER_HIT, 0.85f, 1),
		TOY(SE_HAMMER_SWING, 0.70f, 3),
		TOY(SE_HAMMER_WAVE_HIT, 0.85f, 1),
		TOY(SE_KNUCKLE_RUSH_HIT, 0.90f, 1),
		TOY(SE_KNUCKLE_SWING, 0.60f, 3),
		TOY(SE_KATANA_SWING2, 0.70f, 3),
		TOY(SE_KATANA_SWING3, 0.80f, 3),
		TOY(SE_KATANA_ARRIVE, 0.80f, 1),
		TOY(SE_LASER_HIT, 0.70f, 1),
		TOY(SE_LASER_FULL, 0.70f, 1),
		TOY(SE_LASER_PIERCE, 0.90f, 1),
		TOY(SE_SPEAR_SWING, 0.60f, 3),
		TOY(SE_FLAIL_HEAVY, 0.90f, 1),
		TOY(SE_FLAIL_REWIND, 0.60f, 1),
		TOY(SE_MISSILE_EMPTY, 0.60f, 1),
		TOY(SE_MISSILE_FLY, 0.25f, 1),
		TOY(SE_GIMMICK_PAD, 0.80f, 1),
		TOY(SE_GIMMICK_BELT, 0.60f, 1),
		TOY(SE_GIMMICK_PILLAR_CRACK, 0.80f, 1),
		TOY(SE_GIMMICK_PILLAR_FALL, 1.00f, 1),
		TOY(SE_GIMMICK_PILLAR_HIT, 0.85f, 1),
		TOY(SE_MENU_INVALID, 0.7f, 1),
		TOY(SE_MENU_COLOR, 0.7f, 1),
		TOY(SE_MENU_READY, 0.7f, 1),
		TOY(SE_MENU_OPTIONS_OPEN, 0.7f, 1),
		TOY(SE_MENU_OPTIONS_CLOSE, 0.7f, 1),
		TOY(SE_MENU_STICKER, 0.7f, 1),
		TOY(SE_MENU_BOOT, 0.7f, 1),
		TOY(SE_MATCH_THREE, 0.7f, 1),
		TOY(SE_MATCH_TWO, 0.7f, 1),
		TOY(SE_MATCH_ONE, 0.7f, 1),
		TOY(SE_MATCH_CROWN, 0.7f, 1),
		TOY(SE_MATCH_KO, 0.7f, 3),
		TOY(SE_MATCH_DOUBLE, 0.7f, 1),
		TOY(SE_MATCH_TRIPLE, 0.7f, 1),
		TOY(SE_MATCH_MULTI, 0.7f, 1),
		TOY(SE_MATCH_FINISH, 0.7f, 1),
		TOY(SE_MATCH_VS, 0.7f, 1),
		TOY(SE_RESULT_TALLY, 0.7f, 1),
		TOY(SE_RESULT_FIRST, 0.7f, 1),
		TOY(SE_RESULT_MEDAL, 0.7f, 1),
		TOY(SE_RESULT_CONFETTI, 0.7f, 1),
		TOY(SE_RESULT_POSE, 0.7f, 1),
		TOY(SE_OUT_TOP, 0.7f, 1),
		TOY(SE_TENTACLE_RETURN, 0.7f, 1),
		TOY(SE_KNUCKLE_PIN, 0.7f, 1),
		TOY(SE_LASER_CANCEL, 0.7f, 1),
		TOY(SE_SPEAR_LEAP, 0.7f, 1),
		TOY(SE_SPEAR_DIVE, 0.7f, 1),
		TOY(SE_SPEAR_FALL, 0.7f, 1),
		TOY(SE_SPEAR_SLAM, 0.7f, 1),
		TOY(SE_SPEAR_STAB3, 0.7f, 1),
		TOY(SE_FLAIL_STOP, 0.7f, 1),
		TOY(SE_MISSILE_ARM, 0.7f, 1),
		TOY(SE_MISSILE_LOCKED, 0.7f, 1),
		TOY(SE_GIMMICK_BELT_HIT, 0.7f, 1),
		TOY(SE_GIMMICK_PILLAR_WARN, 0.7f, 1),
		TOY(SE_STUN_LOOP, 0.7f, 1),
		TOY(SE_SLOW_ON, 0.7f, 1),
		TOY(SE_SLOW_OFF, 0.7f, 1),
		TOY(SE_THORN, 0.7f, 1),
		TOY(SE_HIDE_ON, 0.7f, 1),
		TOY(SE_HIDE_OFF, 0.7f, 1),
		TOY(SE_STRONG_WARN, 0.7f, 1),
		TOY(SE_STRONG_APPEAR, 0.7f, 1),
		TOY(SE_STRONG_PICK, 0.7f, 1),
		TOY(SE_STRONG_FIST, 0.7f, 1),
		TOY(SE_STRONG_HIT, 0.7f, 1),
		TOY(SE_STRONG_LEAP, 0.7f, 1),
		TOY(SE_STRONG_DIVE, 0.7f, 1),
		TOY(SE_STRONG_SLAM, 0.7f, 1),
		TOY(SE_STRONG_WAVE, 0.7f, 1),
		TOY(SE_STRONG_RETURN, 0.7f, 1),
		TOY(SE_AMBIENT_ROOM, 0.22f, 1),
		TOY(SE_AMBIENT_STATION, 0.22f, 1),
		TOY(SE_AMBIENT_CITY, 0.22f, 1),
		TOY(SE_AMBIENT_MARKET, 0.22f, 1),
		TOY(SE_AMBIENT_ARENA, 0.22f, 1),
		TOY(SE_AMBIENT_POST, 0.22f, 1),
		TOY(SE_AMBIENT_ISLAND, 0.22f, 1),
		TOY(SE_MOVE_STEP_DESK, 0.30f, 4),
		TOY(SE_MOVE_STEP_BLOCK, 0.30f, 4),
		TOY(SE_MOVE_STEP_PLASTIC, 0.30f, 4),
		TOY(SE_MOVE_STEP_BOOK, 0.30f, 4),
		TOY(SE_MOVE_STEP_CLOTH, 0.30f, 4),
		TOY(SE_MOVE_STEP_RUBBER, 0.30f, 4),
		TOY(SE_SPEAR_SWING2, 0.7f, 3),
		TOY(SE_SPEAR_SWING3, 0.7f, 3),
		TOY(SE_MENU_BATTLE_PREVIEW, 0.7f, 1),
		TOY(SE_MENU_TUTORIAL, 0.7f, 1),
		TOY(SE_MENU_LOAD, 0.7f, 1),
		TOY(SE_MENU_DISCONNECT, 0.7f, 1),
		TOY(SE_MENU_RECONNECT, 0.7f, 1),
		TOY(SE_RESULT_SECOND, 0.7f, 1),
		TOY(SE_RESULT_THIRD, 0.7f, 1),
		TOY(SE_RESULT_FOURTH, 0.7f, 1),
		TOY(SE_ARM_COMBINE, 0.7f, 1),
		TOY(SE_MATCH_TICK3, 0.7f, 1),
		TOY(SE_MATCH_TICK2, 0.7f, 1),
		TOY(SE_MATCH_TICK1, 0.7f, 1),
		TOY(SE_MENU_JOIN1, 0.7f, 1),
		TOY(SE_MENU_JOIN2, 0.7f, 1),
		TOY(SE_MENU_JOIN3, 0.7f, 1),
		TOY(SE_MENU_JOIN4, 0.7f, 1),
		TOY(SE_TENTACLE_EQUIP, 0.7f, 1),
		TOY(SE_HAMMER_EQUIP, 0.7f, 1),
		TOY(SE_KNUCKLE_EQUIP, 0.7f, 1),
		TOY(SE_KATANA_EQUIP, 0.7f, 1),
		TOY(SE_LASER_EQUIP, 0.7f, 1),
		TOY(SE_SPEAR_EQUIP, 0.7f, 1),
		TOY(SE_FLAIL_EQUIP, 0.7f, 1),
		TOY(SE_MISSILE_EQUIP, 0.7f, 1),
		TOY(SE_ARM_SET, 0.74f, 1),
		TOY(SE_ARM_WIND, 0.74f, 1),
		TOY(SE_ARM_ABORT, 0.74f, 1),
		TOY(SE_ARM_STOW, 0.74f, 1),
		TOY(SE_ARM_CREAK, 0.52f, 1),
		TOY(SE_ARM_DEBRIS, 0.74f, 1),
		TOY(SE_ARM_FIT_L, 0.74f, 1),
		TOY(SE_ARM_FIT_R, 0.74f, 1),
		TOY(SE_ARM_PAIR, 0.74f, 1),
		TOY(SE_TENTACLE_LIMIT, 0.74f, 1),
		TOY(SE_TENTACLE_STRAIN, 0.52f, 1),
		TOY(SE_TENTACLE_ACCEL, 0.74f, 1),
		TOY(SE_TENTACLE_RECOIL, 0.74f, 1),
		TOY(SE_HAMMER_RAISE, 0.74f, 1),
		TOY(SE_HAMMER_BOUNCE, 0.74f, 1),
		TOY(SE_HAMMER_GROUND, 0.68f, 1),
		TOY(SE_HAMMER_TABLE, 0.74f, 1),
		TOY(SE_KNUCKLE_COIL, 0.74f, 1),
		TOY(SE_KNUCKLE_POP, 0.68f, 1),
		TOY(SE_KNUCKLE_WIND, 0.74f, 1),
		TOY(SE_KNUCKLE_BRAKE, 0.74f, 1),
		TOY(SE_KATANA_SECOND, 0.74f, 1),
		TOY(SE_KATANA_THIRD, 0.68f, 1),
		TOY(SE_KATANA_DRAW, 0.74f, 1),
		TOY(SE_KATANA_DELAY, 0.68f, 1),
		TOY(SE_KATANA_SHEATH, 0.74f, 1),
		TOY(SE_LASER_SUSTAIN, 0.52f, 1),
		TOY(SE_LASER_PASS, 0.74f, 1),
		TOY(SE_LASER_COOL, 0.74f, 1),
		TOY(SE_LASER_FADE, 0.74f, 1),
		TOY(SE_SPEAR_SECOND, 0.74f, 1),
		TOY(SE_SPEAR_AIM, 0.74f, 1),
		TOY(SE_SPEAR_INHALE, 0.74f, 1),
		TOY(SE_SPEAR_EXTRACT, 0.74f, 1),
		TOY(SE_FLAIL_ACCEL, 0.74f, 1),
		TOY(SE_FLAIL_MAX, 0.52f, 1),
		TOY(SE_FLAIL_CAST, 0.74f, 1),
		TOY(SE_FLAIL_CATCH, 0.74f, 1),
		TOY(SE_FLAIL_LIGHT, 0.74f, 1),
		TOY(SE_FLAIL_CASTHIT, 0.68f, 1),
		TOY(SE_MISSILE_VOLLEY, 0.68f, 1),
		TOY(SE_MISSILE_NEAR, 0.74f, 1),
		TOY(SE_MISSILE_PASS, 0.74f, 1),
		TOY(SE_MISSILE_TERRAIN, 0.74f, 1),
		TOY(SE_MISSILE_CLUSTER, 0.68f, 1),
		TOY(SE_STRONG_RIFT, 0.74f, 1),
		TOY(SE_STRONG_IDLE, 0.42f, 1),
		TOY(SE_STRONG_TRANSFORM, 0.68f, 1),
		TOY(SE_STRONG_AURA, 0.42f, 1),
		TOY(SE_STRONG_GATE, 0.68f, 1),
		TOY(SE_STRONG_SEAL, 0.74f, 1),
		TOY(SE_STRONG_MARK, 0.74f, 1),
		TOY(SE_STRONG_QUAKE, 0.68f, 1),
		TOY(SE_STRONG_DEFEAT, 0.68f, 1),
		TOY(SE_HIT_PULL, 0.74f, 1),
		TOY(SE_HIT_FREEZE, 0.74f, 1),
		TOY(SE_HIT_SUB, 0.68f, 1),
		TOY(SE_HIT_ROCKET, 0.74f, 1),
		TOY(SE_OUT_DISTANCE, 0.74f, 1),
		TOY(SE_OUT_STAR, 0.74f, 1),
		TOY(SE_OUT_PIECES, 0.74f, 1),
		TOY(SE_MATCH_SIMUL2, 0.68f, 1),
		TOY(SE_MATCH_SIMUL3, 0.68f, 1),
		TOY(SE_MATCH_BOUNTY, 0.68f, 1),
		TOY(SE_MATCH_SELF, 0.74f, 1),
		TOY(SE_OUT_SAVE, 0.74f, 1),
		TOY(SE_MOVE_START, 0.74f, 1),
		TOY(SE_MOVE_BRAKE, 0.74f, 1),
		TOY(SE_MOVE_PIVOT, 0.52f, 1),
		TOY(SE_MOVE_DROP, 0.42f, 1),
		TOY(SE_MOVE_PLUNGE, 0.74f, 1),
		TOY(SE_MOVE_GATHER, 0.74f, 1),
		TOY(SE_MOVE_REBUILD, 0.74f, 1),
		TOY(SE_MOVE_DRIVE, 0.52f, 3),
		TOY(SE_RESULT_VICTORY, 0.74f, 3),
		TOY(SE_RESULT_SAD, 0.74f, 3),
		TOY(SE_MATCH_ENTRY, 0.74f, 1),
		TOY(SE_MATCH_CLASH, 0.68f, 1),
		TOY(SE_MATCH_HUSH, 0.74f, 1),
		TOY(SE_MATCH_CLIMAX, 0.68f, 1),
		TOY(SE_MATCH_LAST30, 0.74f, 1),
		TOY(SE_MATCH_OVERTAKE, 0.74f, 1),
		TOY(SE_MATCH_DROP, 0.74f, 1),
		TOY(SE_MATCH_CLOCK, 0.52f, 1),
		TOY(SE_MATCH_STAMP, 0.68f, 1),
		TOY(SE_MATCH_TAIL, 0.74f, 1),
		TOY(SE_MENU_REMATCH, 0.74f, 1),
		TOY(SE_MENU_LOGO, 0.74f, 1),
		TOY(SE_MENU_LOGO_DROP, 0.68f, 1),
		TOY(SE_MENU_BLINK, 0.42f, 1),
		TOY(SE_MENU_PAGE, 0.74f, 1),
		TOY(SE_MENU_PASTE, 0.74f, 1),
		TOY(SE_MENU_STARTUP, 0.74f, 4),
		TOY(SE_MENU_UNREADY, 0.74f, 1),
		TOY(SE_MENU_LEAVE, 0.74f, 1),
		TOY(SE_MENU_CPU_ADD, 0.74f, 1),
		TOY(SE_MENU_CPU_REMOVE, 0.74f, 1),
		TOY(SE_MENU_ROULETTE, 0.74f, 1),
		TOY(SE_MENU_RANDOM_PICK, 0.74f, 1),
		TOY(SE_MENU_SLIDER, 0.52f, 11),
		TOY(SE_MENU_RESET, 0.74f, 1),
		TOY(SE_MENU_LOAD_BELL, 0.74f, 1),
		TOY(SE_MENU_POWER, 0.74f, 1),
		TOY(SE_RESULT_CURTAIN, 0.74f, 1),
		TOY(SE_RESULT_PODIUM, 0.74f, 1),
		TOY(SE_RESULT_LAND, 0.74f, 1),
		TOY(SE_RESULT_KOS, 0.74f, 1),
		TOY(SE_RESULT_FALLS, 0.74f, 1),
		TOY(SE_RESULT_ROLL, 0.74f, 1),
		TOY(SE_RESULT_MVP, 0.68f, 1),
		TOY(SE_RESULT_AWARD_TOPKO, 0.74f, 1),
		TOY(SE_RESULT_AWARD_LONGEST, 0.74f, 1),
		TOY(SE_RESULT_AWARD_COLLECT, 0.74f, 1),
		TOY(SE_RESULT_POPPER, 0.74f, 1),
		TOY(SE_RESULT_CLAPS, 0.74f, 1),
		TOY(SE_RESULT_STREAK, 0.74f, 1),
		TOY(SE_RESULT_RECORD, 0.74f, 1),
		TOY(SE_AMBIENT_CLOCK, 0.42f, 1),
		TOY(SE_AMBIENT_BLOCKS, 0.52f, 1),
		TOY(SE_AMBIENT_WINDUP, 0.52f, 1),
		TOY(SE_AMBIENT_BIRDS, 0.42f, 1),
		TOY(SE_AMBIENT_CURTAIN, 0.42f, 1),
		TOY(SE_AMBIENT_MUSICBOX, 0.42f, 1),
		TOY(SE_AMBIENT_TRAIN, 0.42f, 1),
		TOY(SE_AMBIENT_BEAM, 0.52f, 1),
		TOY(SE_AMBIENT_TRAFFIC, 0.42f, 1),
		TOY(SE_AMBIENT_CHATTER, 0.42f, 1),
		TOY(SE_AMBIENT_CHEER, 0.52f, 1),
		TOY(SE_AMBIENT_GUST, 0.42f, 1),
		TOY(SE_GUIDE_SHOW, 0.74f, 1),
		TOY(SE_GUIDE_NEXT, 0.52f, 1),
		TOY(SE_GUIDE_GOOD, 0.74f, 1),
		TOY(SE_GUIDE_RETRY, 0.74f, 1),
		TOY(SE_GUIDE_CLEAR, 0.74f, 1),
		TOY(SE_GUIDE_BOOK, 0.74f, 1),
		TOY(SE_GUIDE_DEMO, 0.74f, 1),
		TOY(SE_GUIDE_WAKE, 0.74f, 1),
		TOY(SE_GUIDE_PV, 0.68f, 1),
	};
#undef TOY
	constexpr bool ValidTable()
	{
		for (int i = 0; i < SE_COUNT; ++i) {
			if (SE_TABLE[i].Id != i || SE_TABLE[i].Count < 1 || SE_TABLE[i].Count > MAX_VARIANTS) return false;
		}
		return true;
	}
	static_assert(ValidTable(), "音の並びと候補数を確認してください");
	static_assert(sizeof(SE_TABLE) / sizeof(SE_TABLE[0]) == SE_COUNT, "SE_TABLE に全部の SE_ID を1行ずつ書く");

	/// 読み込んだ効果音（候補ごとの音の番号と、表の音量）
	struct SE_LOADED
	{
		int Sounds[MAX_VARIANTS];
		int Preview[MAX_VARIANTS]; // 欠損時もファイル名と試聴番号をずらさない
		int Count = 0;
		float Volume = 1.0f;
	};

	SE_LOADED s_Loaded[SE_COUNT];
	// 候補を選ぶ乱数。ゲームの乱数（オンラインで全員そろえる）とは別にする。
	std::minstd_rand s_Random(12345u);
	SE_LISTENER s_Listeners[SE_LISTENER_MAX];
	int s_ListenerCount = 0;
	// オプションの音量の段（ジャンルごと。SeInitialize では戻さない）
	int s_VolumeLevels[SE_VOLUME_COUNT] = { VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL, VOLUME_DEFAULT_LEVEL };

	// 効果音がどのジャンルの音量で鳴るか。
	SE_VOLUME GetGenre(SE_ID id)
	{
		switch (id) {
		case SE_RESULT_VICTORY:
		case SE_RESULT_SAD:
		case SE_MENU_REMATCH:
		case SE_MENU_LOGO:
		case SE_MENU_LOGO_DROP:
		case SE_MENU_BLINK:
		case SE_MENU_PAGE:
		case SE_MENU_PASTE:
		case SE_MENU_STARTUP:
		case SE_MENU_UNREADY:
		case SE_MENU_LEAVE:
		case SE_MENU_CPU_ADD:
		case SE_MENU_CPU_REMOVE:
		case SE_MENU_ROULETTE:
		case SE_MENU_RANDOM_PICK:
		case SE_MENU_SLIDER:
		case SE_MENU_RESET:
		case SE_MENU_LOAD_BELL:
		case SE_MENU_POWER:
		case SE_RESULT_CURTAIN:
		case SE_RESULT_PODIUM:
		case SE_RESULT_LAND:
		case SE_RESULT_KOS:
		case SE_RESULT_FALLS:
		case SE_RESULT_ROLL:
		case SE_RESULT_MVP:
		case SE_RESULT_AWARD_TOPKO:
		case SE_RESULT_AWARD_LONGEST:
		case SE_RESULT_AWARD_COLLECT:
		case SE_RESULT_POPPER:
		case SE_RESULT_CLAPS:
		case SE_RESULT_STREAK:
		case SE_RESULT_RECORD:
		case SE_GUIDE_SHOW:
		case SE_GUIDE_NEXT:
		case SE_GUIDE_GOOD:
		case SE_GUIDE_RETRY:
		case SE_GUIDE_CLEAR:
		case SE_GUIDE_BOOK:
		case SE_GUIDE_DEMO:
		case SE_GUIDE_WAKE:
		case SE_GUIDE_PV:
		case SE_MENU_INVALID:
		case SE_MENU_COLOR:
		case SE_MENU_READY:
		case SE_MENU_OPTIONS_OPEN:
		case SE_MENU_OPTIONS_CLOSE:
		case SE_MENU_STICKER:
		case SE_MENU_BOOT:
		case SE_RESULT_TALLY:
		case SE_RESULT_FIRST:
		case SE_RESULT_MEDAL:
		case SE_RESULT_CONFETTI:
		case SE_RESULT_POSE:
		case SE_MENU_TUTORIAL:
		case SE_MENU_LOAD:
		case SE_MENU_DISCONNECT:
		case SE_MENU_RECONNECT:
		case SE_RESULT_SECOND:
		case SE_RESULT_THIRD:
		case SE_RESULT_FOURTH:
		case SE_MENU_JOIN1:
		case SE_MENU_JOIN2:
		case SE_MENU_JOIN3:
		case SE_MENU_JOIN4:
		case SE_MENU_CURSOR:
		case SE_MENU_DECIDE:
		case SE_MENU_BACK:
		case SE_MENU_GAME_START:
		case SE_MENU_JOIN:
		case SE_MENU_ALL_READY:
		case SE_MENU_MAP_DECIDED:
		case SE_MENU_CHARACTER:
		case SE_MENU_MAP:
		case SE_MENU_PAUSE_OPEN:
		case SE_MENU_PAUSE_CLOSE:
		case SE_MENU_EDGE:
		case SE_MENU_SAVED:
		case SE_MENU_IP_TYPE:
		case SE_MENU_IP_DELETE:
		case SE_RESULT_RANK:
		case SE_ONLINE_CONNECTED:
		case SE_ONLINE_JOINED:
		case SE_ONLINE_FAILED:
		case SE_ONLINE_LOST:
			return SE_VOLUME_MENU;
		default:
			return SE_VOLUME_BATTLE;
		}
	}

	// ジャンルの音量の倍率（全体は XAudio2 の出口で掛けるので、ここでは掛けない）。
	float GetGenreScale(SE_ID id)
	{
		return static_cast<float>(s_VolumeLevels[GetGenre(id)]) / VOLUME_STEPS;
	}

	// 候補を1つ選んで、決めた大きさ・左右で鳴らす。
	int PlayLoaded(SE_ID id, float volume, bool panned, float pan)
	{
		if (id < 0 || id >= SE_COUNT) return -1;
		const SE_LOADED& loaded = s_Loaded[id];
		if (loaded.Count == 0) return -1;
		const float scale = GetGenreScale(id);
		if (scale <= 0.0f) return -1; // 音量 0 のジャンルは鳴らさない
		const int pick = loaded.Count == 1 ? 0 : static_cast<int>(s_Random() % static_cast<unsigned>(loaded.Count));
		return SoundPlay(loaded.Sounds[pick], volume * scale, 1.0f, panned, pan);
	}
}

namespace
{
	constexpr const char* SONGS[] = {
		"assets/sounds/bgm/A_Open_Box.wav", "assets/sounds/bgm/B_Parade.wav", "assets/sounds/bgm/C_Pocket_Groove.wav"
	};
	constexpr int SONG_COUNT = sizeof(SONGS) / sizeof(SONGS[0]);
	int s_Songs[SONG_COUNT];
	int s_TitleVoice = -1;
	int s_Song = -1;

	void FileName(char (&name)[96], const SE_ENTRY& entry, int variant)
	{
		if (variant == 0) sprintf_s(name, "%s.wav", entry.Name);
		else sprintf_s(name, "%s_v%d.wav", entry.Name, variant + 1);
	}
}

void SeInitialize(void)
{
	s_TitleVoice = s_Song = -1;
	for (int i = 0; i < SONG_COUNT; ++i) s_Songs[i] = SoundLoad(SONGS[i]);
	for (const SE_ENTRY& entry : SE_TABLE) {
		SE_LOADED& loaded = s_Loaded[entry.Id];
		loaded = {};
		loaded.Volume = entry.Volume;
		for (int i = 0; i < entry.Count; ++i) {
			char name[96], path[160];
			FileName(name, entry, i);
			sprintf_s(path, "assets/sounds/se/Toybox/%s", name);
			const int sound = SoundLoad(path);
			loaded.Preview[i] = sound;
			if (sound >= 0) loaded.Sounds[loaded.Count++] = sound;
		}
	}
}

void SePlaySlider(SE_VOLUME volume)
{
	static_assert(SE_TABLE[SE_MENU_SLIDER].Count == VOLUME_STEPS + 1);
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return;
	const auto& slider = s_Loaded[SE_MENU_SLIDER];
	const float scale = volume == SE_VOLUME_MASTER ? 1.0f : static_cast<float>(SeGetVolumeLevel(volume)) / VOLUME_STEPS;
	const int sound = slider.Preview[SeGetVolumeLevel(volume)];
	if (sound >= 0 && scale > 0.0f) SoundPlay(sound, slider.Volume * scale);
}

void SeUpdateTitle(bool title)
{
	if (!title) {
		SoundStop(s_TitleVoice);
		s_TitleVoice = s_Song = -1;
		return;
	}
	if (SoundIsPlaying(s_TitleVoice) || (s_Song >= 0 && s_TitleVoice < 0)) return;
	if (s_Song < 0) SePlay(SE_MENU_LOGO, 0.45f);
	for (int n = 0; n < SONG_COUNT; ++n) {
		s_Song = ToyNextSong(s_Song, SONG_COUNT);
		s_TitleVoice = SoundPlayBackground(s_Songs[s_Song], 0.55f * GetGenreScale(SE_MENU_CURSOR), false);
		if (s_TitleVoice >= 0) break;
	}
}

int SeStartAmbient(SE_ID id)
{
	if (id < 0 || id >= SE_COUNT || !s_Loaded[id].Count) return -1;
	return SoundPlayBackground(s_Loaded[id].Sounds[0], s_Loaded[id].Volume * GetGenreScale(id), true);
}

#ifdef _DEBUG
namespace
{
	int s_PreviewIndex = 0;
	int s_PreviewVoice = -1;
	int PreviewCount()
	{
		int count = 0;
		for (const auto& entry : SE_TABLE) count += entry.Count;
		return count;
	}
	const SE_ENTRY& PreviewEntry(int& variant)
	{
		variant = s_PreviewIndex;
		for (const auto& entry : SE_TABLE) {
			if (variant < entry.Count) return entry;
			variant -= entry.Count;
		}
		return SE_TABLE[0];
	}
}

void SeStopPreview()
{
	SoundStop(s_PreviewVoice);
	s_PreviewVoice = -1;
}

void SePreview(int offset)
{
	SeStopPreview();
	const int count = PreviewCount();
	s_PreviewIndex = (s_PreviewIndex + count + offset % count) % count;
	int variant;
	const SE_ENTRY& e = PreviewEntry(variant);
	const auto& clip = s_Loaded[e.Id];
	s_PreviewVoice = SoundPlay(clip.Preview[variant], GetGenreScale(e.Id) * e.Volume);
}

const char* SePreviewLabel()
{
	static char label[128];
	char name[96];
	int variant;
	const SE_ENTRY& e = PreviewEntry(variant);
	FileName(name, e, variant);
	sprintf_s(label, "%d/%d  %s", s_PreviewIndex + 1, PreviewCount(), name);
	return label;
}
#endif

int SeGetVolumeLevel(SE_VOLUME volume)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return 0;
	return s_VolumeLevels[volume];
}

int SeGetVolumeLevelCount(void)
{
	return VOLUME_STEPS + 1;
}

int SeGetVolumeDefaultLevel(void)
{
	return VOLUME_DEFAULT_LEVEL;
}

void SeSetVolumeLevel(SE_VOLUME volume, int level)
{
	if (volume < 0 || volume >= SE_VOLUME_COUNT) return;
	if (level < 0) level = 0;
	if (level > VOLUME_STEPS) level = VOLUME_STEPS;
	s_VolumeLevels[volume] = level;
	// 全体は出口の音量なので、鳴っている音にもすぐ効く。
	if (volume == SE_VOLUME_MASTER) SoundSetMasterVolume(static_cast<float>(level) / VOLUME_STEPS);
}

int SeGetVolumePercent(SE_VOLUME volume)
{
	return SeGetVolumeLevel(volume) * 100 / VOLUME_STEPS;
}

int SePlay(SE_ID id, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	return PlayLoaded(id, s_Loaded[id].Volume * volume, false, 0.0f);
}

void SeSetListeners(const SE_LISTENER* listeners, int count)
{
	s_ListenerCount = 0;
	for (int i = 0; listeners != nullptr && i < count && i < SE_LISTENER_MAX; ++i) s_Listeners[s_ListenerCount++] = listeners[i];
}

bool SeIsListener(int slot)
{
	for (int i = 0; i < s_ListenerCount; ++i) {
		if (s_Listeners[i].Slot == slot) return true;
	}
	return false;
}

int SePlayAt(SE_ID id, const VEC3& position, int slotA, int slotB, float volume)
{
	if (id < 0 || id >= SE_COUNT) return -1;
	// 聞き手がいない（試合の外）ときは、場所を使わずに鳴らす。
	if (s_ListenerCount == 0) return SePlay(id, volume);
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, slotA, slotB);
	return PlayLoaded(id, s_Loaded[id].Volume * volume * mix.Volume, true, mix.Pan);
}

void SeVoice::Play(SE_ID id, float volume)
{
	Stop();
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::Keep(SE_ID id, float volume)
{
	if (IsPlaying()) return;
	m_Spatial = false;
	m_Voice = SePlay(id, volume);
}

void SeVoice::PlayAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	Stop();
	if (id < 0 || id >= SE_COUNT) return;
	m_Spatial = true;
	m_Volume = s_Loaded[id].Volume * volume * GetGenreScale(id);
	m_SlotA = slotA;
	m_Voice = SePlayAt(id, position, slotA, -1, volume);
}

void SeVoice::KeepAt(SE_ID id, const VEC3& position, int slotA, float volume)
{
	if (IsPlaying()) MoveTo(position);
	else PlayAt(id, position, slotA, volume);
}

void SeVoice::MoveTo(const VEC3& position)
{
	if (!m_Spatial || s_ListenerCount == 0 || !IsPlaying()) return;
	const SE_MIX mix = SeSpatialCalcMix(s_Listeners, s_ListenerCount, position, m_SlotA, -1);
	SoundSetMix(m_Voice, m_Volume * mix.Volume, mix.Pan);
}

void SeVoice::Stop(void)
{
	SoundStop(m_Voice);
	m_Voice = -1;
}

bool SeVoice::IsPlaying(void) const
{
	return SoundIsPlaying(m_Voice);
}

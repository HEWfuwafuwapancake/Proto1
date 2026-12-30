#include "game/armcapsule.h"
#include "core/gametime.h"
#include "game/arm.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "physics/strongestcalc.h"
#include "render/shape.h"

// 調整用の値
static constexpr float STRONGEST_PHASE_SPAWN_RATE = 2.0f; // 最強カプセルが出る残り時間（残り60秒）からの、出る速さの倍率（2026-12-10）

// 調整用の値（描画だけ）
static constexpr float CAPSULE_RADIUS = 0.38f;
static constexpr float CAPSULE_HEIGHT = 1.1f;
static constexpr float CAPSULE_FLOAT_HEIGHT = 0.15f;
static constexpr float CAPSULE_BOB_HEIGHT = 0.1f;
static constexpr float CAPSULE_BOB_SPEED = 3.0f;
static_assert(ArmCapsuleCalc::TYPE_COUNT == ARM_TYPE_STRONGEST, "袋には最強アームと素手以外の腕を入れる");
static_assert(sizeof(ARM_CAPSULE_COLORS) / sizeof(ARM_CAPSULE_COLORS[0]) == ArmCapsuleCalc::TYPE_COUNT, "腕ごとに色を設定する");

void ArmCapsule::Initialize(const Stage& stage)
{
	m_Stage = &stage;
}

void ArmCapsule::Reset(uint32_t seed)
{
	m_Shown.fill(false);
	m_Calc.Start(m_Stage->GetStage(), seed);
}

void ArmCapsule::Finalize()
{
	m_Calc = {};
	m_Stage = nullptr;
}

void ArmCapsule::Update(FighterManager& fighters, ArmManager* arms, int remainingSeconds)
{
	// 最強カプセルが出る残り時間からは、最強アームにすぐやられても腕を拾い直せるよう、出る速さを上げる。
	const bool strongestPhase = remainingSeconds <= StrongestCapsuleCalc::SPAWN_REMAINING_SECONDS;
	m_Calc.Step(m_Stage->GetStage(), GameTimeGetDeltaTime(), strongestPhase ? STRONGEST_PHASE_SPAWN_RATE : 1.0f);
	constexpr float centerHeight = CAPSULE_FLOAT_HEIGHT + CAPSULE_HEIGHT * 0.5f;
	for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
		const auto& item = m_Calc.GetItems()[i];
		if (!item.Active || m_Shown[i]) continue;
		fighters.SpawnCapsuleToy(Vec3Add(item.Position, { 0, centerHeight, 0 }), ARM_CAPSULE_COLORS[item.Type]);
		m_Shown[i] = true;
	}
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const Fighter& fighter = fighters.GetFighter(slot);
		if (!fighter.IsHuman() || !fighter.CanUseArms()) continue;
		const int index = m_Calc.FindTouching(fighter.GetBody());
		if (index >= 0 && arms[slot].TryEquipPickup(static_cast<ARM_TYPE>(m_Calc.GetItems()[index].Type))) {
			static constexpr SE_ID equip[ArmCapsuleCalc::TYPE_COUNT] = {
				SE_TENTACLE_EQUIP, SE_HAMMER_EQUIP, SE_KNUCKLE_EQUIP, SE_LASER_EQUIP,
				SE_KATANA_EQUIP, SE_FLAIL_EQUIP, SE_SPEAR_EQUIP, SE_MISSILE_EQUIP
			};
			const auto& item = m_Calc.GetItems()[index];
			SePlayAt(equip[item.Type], item.Position, slot, -1, 0.55f);
			fighters.RecordPickup(slot);
			fighters.SpawnCapsuleToy(Vec3Add(item.Position, { 0, centerHeight, 0 }), ARM_CAPSULE_COLORS[item.Type], slot);
			m_Shown[index] = false;
			m_Calc.Remove(index);
		}
	}
}

void ArmCapsule::Draw() const
{
	const float height = CAPSULE_FLOAT_HEIGHT + CAPSULE_BOB_HEIGHT * sinf(GameTimeGetElapsed() * CAPSULE_BOB_SPEED);
	for (const auto& item : m_Calc.GetItems()) {
		if (!item.Active) continue;
		const VEC3& p = item.Position;
		ShapeDrawCapsule({ p.X, p.Y + height, p.Z }, CAPSULE_RADIUS, CAPSULE_HEIGHT, ARM_CAPSULE_COLORS[item.Type]);
	}
}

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
// 触手・ハンマー・ナックル・レーザー・刀・モーニングスター・槍・ミサイルの順。
static constexpr XMFLOAT4 CAPSULE_COLORS[] = {
	{ 0.82f, 0.25f, 0.72f, 1.0f }, { 1.0f, 0.72f, 0.15f, 1.0f },
	{ 0.95f, 0.26f, 0.18f, 1.0f }, { 0.20f, 0.90f, 0.42f, 1.0f },
	{ 0.45f, 0.95f, 1.0f, 1.0f },
	{ 0.55f, 0.55f, 0.62f, 1.0f }, { 0.85f, 0.65f, 0.4f, 1.0f },
	{ 0.45f, 0.05f, 0.15f, 1.0f }, // ミサイル：ワインレッド（ナックルの赤より暗く）
};
static_assert(ArmCapsuleCalc::TYPE_COUNT == ARM_TYPE_STRONGEST, "袋には最強アームと素手以外の腕を入れる");
static_assert(sizeof(CAPSULE_COLORS) / sizeof(CAPSULE_COLORS[0]) == ArmCapsuleCalc::TYPE_COUNT, "腕ごとに色を設定する");

void ArmCapsule::Initialize(const Stage& stage)
{
	m_Stage = &stage;
}

void ArmCapsule::Reset(uint32_t seed)
{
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
		ShapeDrawCapsule({ p.X, p.Y + height, p.Z }, CAPSULE_RADIUS, CAPSULE_HEIGHT, CAPSULE_COLORS[item.Type]);
	}
}

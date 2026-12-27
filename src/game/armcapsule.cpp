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
	m_Calc.Start(m_Stage->GetStage(), seed);
}

void ArmCapsule::Finalize()
{
	m_Calc = {};
	m_Stage = nullptr;
}

void ArmCapsule::ResetTutorial()
{
	const STAGE& stage = m_Stage->GetStage();
	std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY> items{};
	static constexpr VEC3 positions[9] = {
		{ -4, 0, -2 }, { 0, 0, -2 }, { 4, 0, -2 },
		{ -4, 0, 3 }, { 0, 0, 3 }, { 4, 0, 3 },
		{ -12, 0, 11 }, { 12, 0, -11 }, { 12, 0, 11 }
	};
	for (int i = 0; i < 9; ++i) {
		VEC3 p = positions[i];
		p.X *= stage.HalfWidth / 15.0f;
		p.Z *= stage.HalfDepth / 15.0f;
		p.Y = stage.TopY;
		items[i] = { p, i, true };
		m_TutorialRespawn[i] = 0;
	}
	m_Calc.SetFixedItems(items);
}

int ArmCapsule::UpdateTutorial(FighterManager& fighters, ArmManager& arms)
{
	const Fighter& player = fighters.GetFighter(0);
	const auto position = player.GetPosition();
	for (int i = 0; i < 9; ++i) {
		const auto& item = m_Calc.GetItems()[i];
		if (item.Active) continue;
		m_TutorialRespawn[i] -= GameTimeGetDeltaTime();
		const float dx = position.x - item.Position.X, dz = position.z - item.Position.Z;
		if (m_TutorialRespawn[i] <= 0 && dx * dx + dz * dz > 2.25f) m_Calc.Restore(i);
	}
	if (!player.CanUseArms()) return -1;
	const int index = m_Calc.FindTouching(player.GetBody());
	if (index < 0) return -1;
	const auto type = static_cast<ARM_TYPE>(m_Calc.GetItems()[index].Type);
	if (type == ARM_TYPE_STRONGEST) arms.TryEquipStrongest();
	else if (!arms.TryEquipPickup(type)) {
		// 両腕が埋まっている場合は、最強アームを外すか右手を交換する。
		if (arms.GetType(0) == ARM_TYPE_STRONGEST) arms.DebugSetTypes(ARM_TYPE_NONE, type);
		else arms.DebugSetTypes(arms.GetType(0), type);
	}
	m_Calc.Remove(index);
	m_TutorialRespawn[index] = 2.0f;
	return type;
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
		const XMFLOAT4 color = item.Type == ARM_TYPE_STRONGEST ? XMFLOAT4{ 1.0f, 0.78f, 0.15f, 1.0f } : ARM_CAPSULE_COLORS[item.Type];
		ShapeDrawCapsule({ p.X, p.Y + height, p.Z }, CAPSULE_RADIUS, CAPSULE_HEIGHT, color);
	}
}

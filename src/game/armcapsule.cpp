#include "game/armcapsule.h"
#include "core/gametime.h"
#include "core/shader.h"
#include "game/arm.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "game/strongestcapsule.h"
#include "physics/strongestcalc.h"
#include "render/shape.h"
#include "render/texture.h"

// 調整用の値
static constexpr float STRONGEST_PHASE_SPAWN_RATE = 2.0f; // 最強カプセルが出る残り時間（残り60秒）からの、出る速さの倍率（2026-12-10）

// 調整用の値（描画だけ）
static constexpr float CAPSULE_RADIUS = 0.52f;
static constexpr float CAPSULE_HEIGHT = 1.1f;
static constexpr float CAPSULE_FLOAT_HEIGHT = 0.15f;
static constexpr float CAPSULE_BOB_HEIGHT = 0.1f;
static constexpr float CAPSULE_BOB_SPEED = 3.0f;
static_assert(ArmCapsuleCalc::TYPE_COUNT == ARM_TYPE_STRONGEST, "袋には最強アームと素手以外の腕を入れる");
static_assert(sizeof(ARM_CAPSULE_COLORS) / sizeof(ARM_CAPSULE_COLORS[0]) == ArmCapsuleCalc::TYPE_COUNT, "腕ごとに色を設定する");

// 静止ポーズの全長の目安（m）。触手・ハンマー・拳・レーザー・刀・鉄球・槍・ミサイル・最強。
static constexpr float DISPLAY_LENGTH[] = { 1.90f, 2.20f, 1.60f, 2.10f, 3.10f, 1.90f, 2.35f, 1.68f, 1.5f };
static_assert(sizeof(DISPLAY_LENGTH) / sizeof(float) == ARM_TYPE_STRONGEST + 1);
static constexpr XMFLOAT4 WHITE{ 1, 1, 1, 1 };
static constexpr XMFLOAT4 GOLD{ 1, 0.68f, 0.08f, 1 };
static constexpr XMFLOAT4 PURPLE{ 0.47f, 0.09f, 0.86f, 1 };

void ArmCapsule::Initialize(const Stage& stage)
{
	m_Stage = &stage;
	for (int i = 0; i < ArmCapsuleCalc::TYPE_COUNT; ++i)
		m_Icons[i] = TextureLoadFromFile(ArmGetIconFile(static_cast<ARM_TYPE>(i)));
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
	for (auto& icon : m_Icons) SAFE_RELEASE(icon);
}

void ArmCapsule::ResetTutorial()
{
	const STAGE& stage = m_Stage->GetStage();
	std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY> items{};
	static constexpr VEC3 positions[TUTORIAL_COUNT] = {
		{ -4, 0, -2 }, { 0, 0, -2 }, { 4, 0, -2 },
		{ -4, 0, 3 }, { 0, 0, 3 }, { 4, 0, 3 },
		{ -12, 0, 11 }, { 12, 0, -11 }, { 12, 0, 11 }
	};
	for (int i = 0; i < TUTORIAL_COUNT; ++i) {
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
	for (int i = 0; i < TUTORIAL_COUNT; ++i) {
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
	arms.EquipTutorial(type);
	if (type == ARM_TYPE_STRONGEST) {
		SePlay(SE_STRONG_PICK, 0.55f);
		fighters.SpawnEffect(EFFECT_SPARKLE, m_Calc.GetItems()[index].Position, { 0, 1, 0 });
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

void ArmCapsule::DrawShell(const ArmManager& arms, int type, const VEC3& center, float r)
{
	const bool rare = type == ARM_TYPE_STRONGEST;
	const XMFLOAT3 c{ center.X, center.Y, center.Z };
	const auto& trim = rare ? GOLD : WHITE;
	ShapeDrawHemisphere(c, r, false, rare ? PURPLE : ARM_CAPSULE_COLORS[type]);
	ShapeDrawCylinder({ c.x, c.y - r * 0.09f, c.z }, { c.x, c.y + r * 0.04f, c.z }, r * 1.02f, trim);

	// カメラが上を向いても下を向いても器の内側から床が透けないようにする。
	ShapeDrawEllipsoid(c, { r, r * 0.045f, r }, rare ? PURPLE : ARM_CAPSULE_COLORS[type]);

	// 表彰台と同じ静止ポーズ。鉄球は手首から下がるため、肩を上げて中央に寄せる。
	auto pose = CapsulePose::Make(r, GameTimeGetElapsed(), DISPLAY_LENGTH[type]);
	if (type == ARM_TYPE_KNUCKLE) pose.Shoulder.Y += 0.045f * r; // 拳の下の装甲を底から離す
	if (type == ARM_TYPE_FLAIL) {
		pose.Shoulder = Vec3Scale(pose.Direction, -0.30f * r);
		pose.Shoulder.Y = 0.55f * r;
	}
	const VEC3 shoulder = Vec3Add(center, pose.Shoulder);
	arms.GetDisplayArm(static_cast<ARM_TYPE>(type)).DrawDisplay(shoulder, pose.Direction, pose.Scale);
	if (rare) ShapeDrawSphere(c, 0.80f * r, { 1, 0.86f, 0.25f, 0.16f }); // 拳のまわりの金色の光
	ShapeDrawHemisphere(c, r, true, { 0.70f, 0.94f, 1, 0.22f });

	// ドームの曲面に沿う二つの反射光。
	XMMATRIX view, inverse;
	XMFLOAT2 projection;
	Shader_GetBillboardCamera(view, inverse, projection);
	const XMVECTOR origin = XMVectorSet(c.x, c.y, c.z, 1);
	const XMVECTOR toward = XMVector3Normalize(inverse.r[3] - origin);
	for (int i = 0; i < 2; ++i) {
		const float size = r * (i ? 0.032f : 0.066f);
		const XMVECTOR normal = XMVector3Normalize(toward - inverse.r[0] * (i ? 1.1f : 0.84f) + inverse.r[1] * (i ? 0.46f : 0.78f));
		if (XMVectorGetY(normal) < 0.16f) continue;
		XMFLOAT3 spot;
		XMStoreFloat3(&spot, origin + normal * r);
		ShapeDrawSphere(spot, size, { 1, 1, 1, 0.82f });
	}
}

void ArmCapsule::Draw(const ArmManager& arms) const
{
	const float height = CAPSULE_FLOAT_HEIGHT + CAPSULE_HEIGHT * 0.5f + CAPSULE_BOB_HEIGHT * sinf(GameTimeGetElapsed() * CAPSULE_BOB_SPEED);
	XMMATRIX view, inverse;
	XMFLOAT2 projection;
	Shader_GetBillboardCamera(view, inverse, projection);
	for (const auto& item : m_Calc.GetItems()) {
		if (!item.Active) continue;
		if (item.Type == ARM_TYPE_STRONGEST) {
			// 練習場だけは、最強カプセルもほかの腕と同じ一覧に並んでいる。
			StrongestCapsule::DrawAt(arms, item.Position);
			continue;
		}
		const VEC3 c = Vec3Add(item.Position, { 0, height, 0 });
		DrawShell(arms, item.Type, c, CAPSULE_RADIUS);
		if (!m_Icons[item.Type]) continue;
		// 視点側の下半球に白い腕マークを付ける。
		const XMVECTOR toward = XMVector3Normalize(inverse.r[3] - XMVectorSet(c.X, c.Y, c.Z, 1));
		XMFLOAT3 badge;
		XMStoreFloat3(&badge, XMVectorSet(c.X, c.Y, c.Z, 1) + CAPSULE_RADIUS * (toward * 1.04f - inverse.r[1] * 0.47f));
		const auto& color = ARM_CAPSULE_COLORS[item.Type];
		ShapeDrawBadge(badge, CAPSULE_RADIUS * 0.56f, m_Icons[item.Type],
			{ color.x * 0.30f, color.y * 0.30f, color.z * 0.30f, 1 });
	}
}

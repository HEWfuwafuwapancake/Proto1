#include "game/strongestcapsule.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "game/arm.h"
#include "game/armcapsule.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "render/shape.h"
#include <math.h>

// 調整用の値（描画だけ）
static constexpr float CAPSULE_RADIUS = 0.72f;
static constexpr float CAPSULE_HEIGHT = 1.4f;
static constexpr float CAPSULE_FLOAT_HEIGHT = 0.25f; // 床から少し浮かせる高さ
static constexpr float CAPSULE_BOB_HEIGHT = 0.12f;
static constexpr float CAPSULE_BOB_SPEED = 2.5f;
static constexpr float BEAM_HEIGHT = 12.0f; // 上へ伸びる光の長さ
static constexpr float BEAM_RADIUS = 0.35f;
static constexpr float SPARKLE_SECONDS = 0.12f; // 上へ昇る粒を出す間隔
static constexpr XMFLOAT4 CAPSULE_COLOR = { 1.0f, 0.82f, 0.3f, 1.0f }; // 金色
static constexpr XMFLOAT4 BEAM_COLOR = { 1.0f, 0.9f, 0.55f, 0.3f }; // 上へ伸びる光（半透明）
static constexpr PARTICLE_COLOR GOLD_TINT = { 1.0f, 0.88f, 0.45f, 1.0f };

void StrongestCapsule::Initialize(const Stage& stage)
{
	m_Stage = &stage;
	Reset();
}

void StrongestCapsule::Reset()
{
	m_Calc.Reset();
	m_Cue = {};
	m_SparkleSeconds = 0.0f;
}

void StrongestCapsule::Finalize()
{
	m_Calc.Reset();
	m_Stage = nullptr;
}

void StrongestCapsule::Update(FighterManager& fighters, ArmManager* arms, int remainingSeconds)
{
	// 最強アームは1本だけ：誰かが持っている間は出さず、持ち主がやられて外れたら、もう一度出す。
	bool held = false;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) held = held || arms[slot].IsUnbreakable(0) || arms[slot].IsUnbreakable(1);
	constexpr float centerHeight = CAPSULE_FLOAT_HEIGHT + CAPSULE_HEIGHT * 0.5f;
	const bool spawned = m_Calc.Step(m_Stage->GetStage(), remainingSeconds, held);
	const auto cue = m_Cue.Step(remainingSeconds, StrongestCapsuleCalc::SPAWN_REMAINING_SECONDS, spawned);
	if (cue == ToySpawnCue::Warning) {
		SePlay(SE_STRONG_WARN);
		SePlay(SE_STRONG_RIFT, 0.53f);
	}
	if (spawned) {
		// 出現：全員に見える白金色の光の柱と音。
		const VEC3 p = m_Calc.GetPosition();
		fighters.SpawnCapsuleToy(Vec3Add(p, { 0, centerHeight, 0 }), CAPSULE_COLOR);
		fighters.SpawnEffect(EFFECT_PILLAR_FALL, p, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		fighters.SpawnEffect(EFFECT_FLASH_WHITE, { p.X, p.Y + 1.0f, p.Z }, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		if (cue == ToySpawnCue::First) SePlay(SE_MATCH_CLIMAX, 0.56f);
		SePlay(cue == ToySpawnCue::First ? SE_STRONG_APPEAR : SE_STRONG_RETURN);
	}
	if (!m_Calc.IsActive()) return;
	m_SparkleSeconds -= GameTimeGetDeltaTime();
	if (m_SparkleSeconds <= 0.0f) {
		m_SparkleSeconds = SPARKLE_SECONDS;
		const VEC3 p = m_Calc.GetPosition();
		fighters.SpawnEffect(EFFECT_SPARKLE, { p.X, p.Y + CAPSULE_FLOAT_HEIGHT + CAPSULE_HEIGHT, p.Z }, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
	}
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const Fighter& fighter = fighters.GetFighter(slot);
		if (!fighter.IsHuman() || !fighter.IsActive() || fighter.IsHeld()) continue;
		if (!m_Calc.IsTouching(fighter.GetBody()) || !arms[slot].TryEquipStrongest()) continue;
		// 取得：全員に見える白金色の光と音。
		const VEC3 p = m_Calc.GetPosition();
		fighters.SpawnCapsuleToy(Vec3Add(p, { 0, centerHeight, 0 }), CAPSULE_COLOR, slot);
		fighters.SpawnBodyEffect(slot, EFFECT_FLASH_WHITE, fighters.GetBodyPoint(slot, 0.6f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		fighters.SpawnBodyEffect(slot, EFFECT_SPARKLE, fighters.GetBodyPoint(slot, 0.6f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		fighters.SpawnBodyEffect(slot, EFFECT_FEET_RING, fighters.GetBodyPoint(slot, 0.05f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		fighters.SpawnEffect(EFFECT_PILLAR_RESPAWN, { p.X, p.Y + BEAM_HEIGHT, p.Z }, { 0.0f, -1.0f, 0.0f }, &GOLD_TINT);
		SePlay(SE_STRONG_PICK, 0.6f);
		SePlay(SE_STRONG_TRANSFORM);
		fighters.RecordPickup(slot);
		m_Calc.Take();
		return;
	}
}

void StrongestCapsule::DrawCrown(const ArmManager& arms, const VEC3& p, float height, float scale)
{
	const float r = CAPSULE_RADIUS * scale;
	const float y = height + CAPSULE_HEIGHT * 0.5f;
	ArmCapsule::DrawShell(arms, ARM_TYPE_STRONGEST, { p.X, y, p.Z }, r);
	// 王冠の帯と、外に開く五つの飾り。
	const float base = y + 0.92f * r;
	ShapeDrawCylinder({ p.X, base, p.Z }, { p.X, base + 0.16f * r, p.Z }, r * 0.40f, CAPSULE_COLOR);
	for (int i = 0; i < 5; ++i) {
		const float a = XM_2PI * i / 5;
		const float x = r * cosf(a), z = r * sinf(a);
		const XMFLOAT3 top{ p.X + x * 0.46f, base + 0.38f * r, p.Z + z * 0.46f };
		ShapeDrawBoxAlong({ p.X + x * 0.32f, base + 0.06f * r, p.Z + z * 0.32f }, top, r * 0.14f, r * 0.14f, CAPSULE_COLOR);
		ShapeDrawSphere(top, r * 0.085f, CAPSULE_COLOR);
	}
	// 紫の器を一周する金の五芒星。
	for (int i = 0; i < 4; ++i) {
		const float a = XM_PIDIV2 * i + 0.5f;
		auto point = [&](int k) {
			const float b = XM_2PI * k / 5;
			const float u = 0.29f * sinf(b);
			const float v = -0.43f + 0.29f * cosf(b);
			const float depth = sqrtf(1.10f - u * u - v * v);
			return XMFLOAT3{ p.X + r * (depth * sinf(a) + u * cosf(a)), y + r * v,
				p.Z + r * (-depth * cosf(a) + u * sinf(a)) };
		};
		for (int k = 0; k < 5; ++k) ShapeDrawCylinder(point(k), point(k + 2), 0.047f * r, CAPSULE_COLOR);
	}
}

void StrongestCapsule::Draw(const ArmManager& arms) const
{
	if (m_Calc.IsActive()) DrawAt(arms, m_Calc.GetPosition());
}

void StrongestCapsule::DrawAt(const ArmManager& arms, const VEC3& p)
{
	const float y = p.Y + CAPSULE_FLOAT_HEIGHT + CAPSULE_BOB_HEIGHT * sinf(GameTimeGetElapsed() * CAPSULE_BOB_SPEED);
	DrawCrown(arms, p, y, 1.0f);
	ShapeDrawCylinder({ p.X, p.Y, p.Z }, { p.X, p.Y + BEAM_HEIGHT, p.Z }, BEAM_RADIUS, BEAM_COLOR);
}

bool StrongestCapsule::StepIntro(int seconds)
{
	if (!m_Calc.StepIntro(m_Stage->GetStage(), seconds)) return false;
	if (GetIntroFrame() == 1) {
		m_Cue.Step(seconds, StrongestCapsuleCalc::SPAWN_REMAINING_SECONDS, true);
		SePlay(SE_MATCH_CLIMAX, 0.56f);
		SePlay(SE_STRONG_APPEAR);
	}
	return true;
}

void StrongestCapsule::DrawIntro(const ArmManager& arms, bool calm) const
{
	const VEC3 p = GetPosition();
	const float t = fminf(1.0f, (float)GetIntroFrame() / GROW_FRAMES);
	const float scale = t * (2.0f - t);
	const float y = p.Y + CAPSULE_FLOAT_HEIGHT;
	DrawCrown(arms, p, y, scale);
	XMFLOAT4 beam = BEAM_COLOR;
	beam.w *= calm ? 0.3f : 2.0f - t;
	ShapeDrawCylinder({ p.X, p.Y, p.Z }, { p.X, p.Y + BEAM_HEIGHT * scale, p.Z }, BEAM_RADIUS * (2.0f - t), beam);
}

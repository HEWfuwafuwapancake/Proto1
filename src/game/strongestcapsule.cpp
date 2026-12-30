#include "game/strongestcapsule.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "game/arm.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "render/shape.h"
#include <math.h>

// 調整用の値（描画だけ）
static constexpr float CAPSULE_RADIUS = 0.5f;
static constexpr float CAPSULE_HEIGHT = 1.4f;
static constexpr float CAPSULE_FLOAT_HEIGHT = 0.25f; // 床から少し浮かせる高さ
static constexpr float CAPSULE_BOB_HEIGHT = 0.12f;
static constexpr float CAPSULE_BOB_SPEED = 2.5f;
static constexpr float FRAME_GROW = 0.12f; // 太い枠を本体より大きくする量
static constexpr float BEAM_HEIGHT = 12.0f; // 上へ伸びる光の長さ
static constexpr float BEAM_RADIUS = 0.35f;
static constexpr float SPARKLE_SECONDS = 0.12f; // 上へ昇る粒を出す間隔
static constexpr XMFLOAT4 CAPSULE_COLOR = { 1.0f, 0.82f, 0.3f, 1.0f }; // 金色
static constexpr XMFLOAT4 FRAME_COLOR = { 1.0f, 0.96f, 0.8f, 0.45f }; // 白金色の枠（半透明）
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

void StrongestCapsule::Draw() const
{
	if (!m_Calc.IsActive()) return;
	const VEC3 p = m_Calc.GetPosition();
	const float y = p.Y + CAPSULE_FLOAT_HEIGHT + CAPSULE_BOB_HEIGHT * sinf(GameTimeGetElapsed() * CAPSULE_BOB_SPEED);
	ShapeDrawCylinder({ p.X, p.Y, p.Z }, { p.X, p.Y + BEAM_HEIGHT, p.Z }, BEAM_RADIUS, BEAM_COLOR);
	ShapeDrawCapsule({ p.X, y, p.Z }, CAPSULE_RADIUS, CAPSULE_HEIGHT, CAPSULE_COLOR);
	ShapeDrawCapsule({ p.X, y - FRAME_GROW, p.Z }, CAPSULE_RADIUS + FRAME_GROW, CAPSULE_HEIGHT + FRAME_GROW * 2.0f, FRAME_COLOR);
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

void StrongestCapsule::DrawIntro(bool calm) const
{
	const VEC3 p = GetPosition();
	const float t = fminf(1.0f, (float)GetIntroFrame() / GROW_FRAMES);
	const float scale = t * (2.0f - t);
	const float y = p.Y + CAPSULE_FLOAT_HEIGHT + 0.5f * CAPSULE_HEIGHT * (1.0f - scale);
	const float rim = FRAME_GROW * scale;
	ShapeDrawCapsule({ p.X, y, p.Z }, CAPSULE_RADIUS * scale, CAPSULE_HEIGHT * scale, CAPSULE_COLOR);
	ShapeDrawCapsule({ p.X, y - rim, p.Z }, CAPSULE_RADIUS * scale + rim, CAPSULE_HEIGHT * scale + rim * 2, FRAME_COLOR);
	XMFLOAT4 beam = BEAM_COLOR;
	beam.w *= calm ? 0.3f : 2.0f - t;
	ShapeDrawCylinder({ p.X, p.Y, p.Z }, { p.X, p.Y + BEAM_HEIGHT * scale, p.Z }, BEAM_RADIUS * (2.0f - t), beam);
}

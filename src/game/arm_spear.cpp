#include "game/arm_spear.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "core/mathutil.h"
#include "game/camera.h"
#include "game/fighter.h"
#include "game/fightermanager.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "physics/playercalc.h"
#include "render/shape.h"

// 調整用の値
static constexpr ARM_COST_ROW COST_ROW = ARM_COST_ROW_SPEAR;
static constexpr float CAMERA_ASSIST = 0.6f; // 中間ロックの強さ（0〜1。ソフトロックの相手へカメラを寄せる。跳躍・急降下の間は 0）
static constexpr float LUNGE_SPEED = 15.0f;
static constexpr float FLIGHT_SPEED_SCALE = 1.5f; // 長押しの跳躍の速さの倍率（軌道は最強アームと同じまま速く進む。2026-12-07）
static constexpr float AIR_THRUST_PITCH = XMConvertToRadians(-25.0f);
static constexpr float THRUST_MAX_HITSTUN = 0.18f; // 高い % でも追撃の間に回避できるようにする。
static constexpr float CHARGE_MOVE_SCALE = 0.3f;
static constexpr float IMPACT_RADIUS = 3.0f;
static constexpr float IMPACT_DAMAGE = 14.0f * ARM_MELEE_DAMAGE_SCALE; // ダメージ・強さには近接の倍率（arm.h）を掛ける（突きは spearcalc の値に掛ける）
static constexpr float IMPACT_POWER = 2.1f * ARM_MELEE_POWER_SCALE;
static constexpr float IMPACT_UP = 0.6f;
static constexpr float HIT_RUMBLE = 1.0f;
static constexpr float HIT_RUMBLE_SECONDS = 0.25f;
static constexpr float THRUST_SE_VOLUME = 0.6f; // 急降下の風切り音。

// 描画。槍は仮の腕モデルと形の部品を使う。
static constexpr float STRAIGHTEN_SECONDS = 0.1f;
static constexpr float EXTEND_SECONDS = 0.05f;
static constexpr float RAISE_PITCH = XMConvertToRadians(25.0f);
static constexpr float CARRY_PITCH = XMConvertToRadians(10.0f);
static constexpr float MODEL_SCALE = 0.08f * Arm::MODEL_SIZE;
static constexpr float ARM_LENGTH = 19.250364f; // arm_shield_base の長さ（cm）。
static constexpr float SPEAR_FRONT = 1.3f;
static constexpr float SPEAR_BACK = 0.5f;
static constexpr float SHAFT_RADIUS = 0.03f;
static constexpr float HEAD_LENGTH = 0.3f;
static constexpr float HEAD_RADIUS = 0.06f;
static constexpr XMFLOAT4 SHAFT_COLOR{ 0.55f, 0.4f, 0.25f, 1.0f };
static constexpr XMFLOAT4 HEAD_COLOR{ 0.85f, 0.88f, 0.95f, 1.0f };
static constexpr ATTACK_CLIP THRUST_CLIPS[] = { ATTACK_CLIP::KnucklePunch, ATTACK_CLIP::KnuckleHook, ATTACK_CLIP::KnucklePunch };
static constexpr float THRUST_CLIP_SECONDS[][SPEAR_THRUST_PHASE_COUNT] = {
	{ 4.0f / 24.0f, 3.0f / 24.0f, 5.0f / 24.0f },
	{ 5.0f / 24.0f, 3.0f / 24.0f, 7.0f / 24.0f },
	{ 4.0f / 24.0f, 3.0f / 24.0f, 5.0f / 24.0f },
};
static constexpr float FLIGHT_CLIP_TIME = 14.0f / 24.0f;
static constexpr XMFLOAT4 PREVIEW_SAFE_COLOR{ 0.25f, 0.82f, 1.0f, 1.0f };
static constexpr XMFLOAT4 PREVIEW_OUT_COLOR{ 1.0f, 0.48f, 0.14f, 1.0f };
static constexpr float PREVIEW_DOT_RADIUS = 0.09f;
static constexpr float PREVIEW_MARK_RADIUS = 0.62f;
static constexpr float PREVIEW_LINE_RADIUS = 0.05f;
static constexpr float PREVIEW_MARK_LIFT = 0.09f;
static constexpr float PREVIEW_OUT_DEPTH = 0.5f; // 場外の×は足元に近い高さまでの軌道の先へ置く。
static constexpr int PREVIEW_RING_SEGMENTS = 16;

SpearArm::SpearArm(int hand, const ARM_LINKS& links) : Arm(hand, links)
{
	m_ArmModel = LoadModel("assets/models/arm_shield_base.obj");
	Reset();
}

void SpearArm::DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3& tip, float size) const
{
	const float scale = MODEL_SCALE * size;
	const XMFLOAT4 color = GetColor(false);
	const VEC3 wrist = DrawAlong(m_ArmModel, shoulder, dir, ARM_LENGTH, scale, color);
	const VEC3 end = Vec3Add(wrist, Vec3Scale(tip, SPEAR_FRONT * size));
	const VEC3 head = Vec3Sub(end, Vec3Scale(tip, HEAD_LENGTH * size));
	const VEC3 butt = Vec3Sub(wrist, Vec3Scale(tip, SPEAR_BACK * size));
	ShapeDrawCylinder({ butt.X, butt.Y, butt.Z }, { head.X, head.Y, head.Z }, SHAFT_RADIUS * size, SHAFT_COLOR);
	ShapeDrawCylinder({ head.X, head.Y, head.Z }, { end.X, end.Y, end.Z }, HEAD_RADIUS * size, HEAD_COLOR);
}

void SpearArm::Reset()
{
	if (m_Flying) Consume(ARM_COST_HOLD_MISS);
	else if (m_Thrust.IsActive()) Consume(ARM_COST_TAP_MISS);
	m_Thrust.Reset();
	m_Flight = {};
	m_FlightStep = {};
	m_Preview.Count = 0;
	m_Charging = false;
	m_DiveSe.Stop();
	m_Flying = false;
	m_Lunging = false;
	m_UseConsumed = true;
	m_Straighten = 0.0f;
	m_Extend = 0.0f;
}

void SpearArm::Consume(ARM_COST_ITEM item)
{
	if (m_UseConsumed) return;
	ConsumeDurability(GetCost(COST_ROW, item));
	m_UseConsumed = true;
}

float SpearArm::GetCameraAssist() const
{
	return m_Flying ? 0.0f : CAMERA_ASSIST;
}

bool SpearArm::IsActive() const
{
	return m_Thrust.IsActive() || m_Charging || m_Flying;
}

bool SpearArm::CanTakeTap() const
{
	return !m_Charging && !m_Flying && m_Thrust.CanTakeTap();
}

bool SpearArm::WillLockOtherHandOnHoldTrigger() const
{
	return m_Charging && !GetPlayer().IsPulled();
}

void SpearArm::StartThrust()
{
	m_Direction = GetAim(false);
	if (IsGuarding()) m_Thrust.BreakCombo();
	m_Thrust.Start(GetPlayer().IsOnGround());
	m_UseConsumed = false;
	m_Lunging = GetPlayer().IsOnGround();
	m_Extend = 0.0f;
}

void SpearArm::StepLunge()
{
	if (!m_Lunging) return;
	if (!GetPlayer().IsOnGround()) {
		m_Lunging = false;
		return;
	}
	m_Direction = GetAim(false);
	TENTACLE_TARGET targets[FIGHTER_COUNT];
	for (int i = 0; i < FIGHTER_COUNT; ++i) targets[i] = GetFighters().GetMeleeTarget(i, GetSlot());
	if (SpearCalcShouldStopLunge(GetShoulder(), GetStrikeDirection(m_Direction), targets, FIGHTER_COUNT)) m_Lunging = false;
}

void SpearArm::CheckThrust(bool entered)
{
	const VEC3 shoulder = GetShoulder();
	const CAPSULE strike{ shoulder, Vec3Add(shoulder, Vec3Scale(m_StrikeDirection, SpearThrustCalc::REACH)), SpearThrustCalc::RADIUS };
	GetFighters().ShowHitCapsule(strike);
	if (entered) StrikePillarsOnLine(strike, m_Thrust.GetTipDamage() * ARM_MELEE_DAMAGE_SCALE, m_Direction);

	bool firstHit = false;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		SPEAR_THRUST_HIT hit;
		if (!target.Available || !m_Thrust.TryContact(i, shoulder, m_StrikeDirection, target.Body, hit)) continue;
		if (!LaunchMeleeTap(i, strike, target.Body, hit.Up, hit.Damage * ARM_MELEE_DAMAGE_SCALE, hit.Power * ARM_MELEE_POWER_SCALE, THRUST_MAX_HITSTUN)) {
			m_Thrust.BreakCombo();
			continue;
		}
		if (m_UseConsumed) continue;
		Consume(ARM_COST_TAP_HIT);
		Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
		PlayHitSe(m_Thrust.GetStage() == 2 ? SE_SPEAR_STAB3 : m_Thrust.GetStage() == 1 ? SE_SPEAR_SECOND : SE_SPEAR_STAB, i);
		firstHit = true;
	}
	if (entered && !firstHit) PlaySe(m_Thrust.GetStage() == 2 ? SE_SPEAR_SWING3 : m_Thrust.GetStage() == 1 ? SE_SPEAR_SWING2 : SE_SPEAR_SWING);
}

VEC3 SpearArm::GetFeet() const
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	return { feet.x, feet.y, feet.z };
}

VEC3 SpearArm::GetFlightAim() const
{
	if (!GetCamera().IsFreeLook() || GetAimTarget() >= 0) return GetAim(false);
	const float yaw = GetPlayer().GetFreeAimYaw(GetCamera().GetYaw());
	return { sinf(yaw), 0.0f, cosf(yaw) };
}

void SpearArm::StartFlight()
{
	m_Direction = GetFlightAim();
	m_Flight = SpearCalcStartFlight(GetFeet(), m_Direction, FLIGHT_SPEED_SCALE);
	m_FlightStep = {};
	m_Flying = true;
	m_UseConsumed = false;
	PlaySe(SE_SPEAR_LEAP);
	GetFighters().SpawnEffect(EFFECT_AIR_RING, GetFeet(), { 0.0f, 1.0f, 0.0f });
}

bool SpearArm::StepBodyMotion(PlayerBodyCalc& body, bool pressed, float dt)
{
	if (!m_Flying) return false;
	if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || dt <= 0.0f) return true;
	if (pressed && !m_Flight.Diving) {
		SpearCalcStartDive(m_Flight);
		PlaySe(SE_SPEAR_INHALE, 0.42f);
		PlaySe(SE_SPEAR_DIVE, THRUST_SE_VOLUME);
	}
	m_Flight.Feet = { body.GetX(), body.GetY(), body.GetZ() };
	const STAGE& stage = GetStage().GetStage();
	if (m_Flight.Diving) {
		m_DiveSe.KeepAt(SE_SPEAR_FALL, m_Flight.Feet, GetSlot(), 0.4f);
		TENTACLE_TARGET targets[FIGHTER_COUNT];
		for (int i = 0; i < FIGHTER_COUNT; ++i) targets[i] = GetFighters().GetTarget(i, GetSlot());
		m_FlightStep = SpearCalcStepFlight(m_Flight, stage, dt, GetPlayer().GetBody(), targets, FIGHTER_COUNT);
	}
	else m_FlightStep = SpearCalcStepFlight(m_Flight, stage, dt);
	body.SetPosition(m_Flight.Feet);
	body.SetVelocity(m_Flight.Velocity);
	body.SetOnGround(m_FlightStep.OnGround);
	return true;
}

void SpearArm::FinishFlight()
{
	if (m_FlightStep.Event == SPEAR_FLIGHT_EVENT::Impact) {
		const VEC3 point = m_FlightStep.Impact;
		int hits = 0;
		Explode(point, IMPACT_RADIUS, IMPACT_DAMAGE, IMPACT_POWER, IMPACT_UP, &hits);
		Consume(hits > 0 ? ARM_COST_HOLD_HIT : ARM_COST_HOLD_MISS);
		GetFighters().SpawnEffect(EFFECT_SHOCK_RING, point, { 0.0f, 1.0f, 0.0f });
		if (m_FlightStep.OnGround) GetFighters().SpawnEffect(EFFECT_DUST_RING_LARGE, point, { 0.0f, 1.0f, 0.0f });
		PlaySe(SE_SPEAR_SLAM);
		if (hits > 0) Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
	}
	else Consume(ARM_COST_HOLD_MISS);
	m_DiveSe.Stop();
	m_Flying = false;
	m_FlightStep = {};
}

void SpearArm::Update(const ARM_INPUT& input)
{
	const float dt = GameTimeGetDeltaTime();
	if (m_Flying) {
		if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || GetPlayer().IsPulled()) FinishFlight();
	}
	else if (m_Charging) {
		if (input.HoldTriggered || !input.Pressed) {
			if (input.HoldTriggered && WillLockOtherHandOnHoldTrigger()) StartFlight();
			m_Charging = false;
			m_Preview.Count = 0;
		}
		else {
			m_Direction = GetFlightAim();
			m_Preview = SpearCalcPredictFlight(GetStage().GetStage(), GetFeet(), m_Direction, dt, FLIGHT_SPEED_SCALE);
		}
	}
	else {
		if (input.Tap && m_Thrust.CanTakeTap()) StartThrust();
		else if (input.HoldStarted && !m_Thrust.IsActive()) {
			m_Thrust.Reset();
			m_Charging = true;
			m_Direction = GetFlightAim();
			m_Preview = SpearCalcPredictFlight(GetStage().GetStage(), GetFeet(), m_Direction, dt, FLIGHT_SPEED_SCALE);
			PlaySe(SE_SPEAR_AIM);
		}
		if (!GetPlayer().IsOnGround() || IsGuarding()) m_Thrust.BreakCombo();
		const ARM_PHASE_STEP step = m_Thrust.Step(dt);
		if (step.Entered == SPEAR_THRUST_STRIKE) {
			m_Lunging = false;
			m_Direction = GetAim(false);
			m_StrikeDirection = m_Thrust.IsAerial() ? GetAerialStrikeDirection(m_Direction, AIR_THRUST_PITCH) : GetStrikeDirection(m_Direction);
		}
		if (m_Thrust.GetPhase() == SPEAR_THRUST_WINDUP) StepLunge();
		if (m_Thrust.GetPhase() == SPEAR_THRUST_STRIKE) CheckThrust(step.Entered == SPEAR_THRUST_STRIKE);
		if (step.Entered == SPEAR_THRUST_RECOVER) Consume(ARM_COST_TAP_MISS);
	}
	const float straightStep = dt / STRAIGHTEN_SECONDS;
	m_Straighten = IsActive() ? fminf(1.0f, m_Straighten + straightStep) : fmaxf(0.0f, m_Straighten - straightStep);
	const float extendStep = dt / EXTEND_SECONDS;
	m_Extend = m_Thrust.GetPhase() == SPEAR_THRUST_STRIKE ? fminf(1.0f, m_Extend + extendStep) : fmaxf(0.0f, m_Extend - extendStep);
}

void SpearArm::DrawPreview() const
{
	if (m_Preview.Count < 2) return;
	const XMFLOAT4 color = m_Preview.Landed ? PREVIEW_SAFE_COLOR : PREVIEW_OUT_COLOR;
	int end = m_Preview.Count - 1;
	if (!m_Preview.Landed) {
		const float markerY = m_Preview.Points[0].Y - PREVIEW_OUT_DEPTH;
		for (int i = 1; i < end; ++i) {
			if (m_Preview.Points[i].Y < markerY) {
				end = i;
				break;
			}
		}
	}
	for (int i = 1; i < end; ++i) {
		const VEC3 p = m_Preview.Points[i];
		ShapeDrawSphere({ p.X, p.Y, p.Z }, PREVIEW_DOT_RADIUS, color);
	}
	const VEC3 p = m_Preview.Points[end];
	const float y = p.Y + PREVIEW_MARK_LIFT;
	const float r = PREVIEW_MARK_RADIUS;
	if (!m_Preview.Landed) {
		ShapeDrawCylinder({ p.X - r, y, p.Z - r }, { p.X + r, y, p.Z + r }, PREVIEW_LINE_RADIUS, color);
		ShapeDrawCylinder({ p.X - r, y, p.Z + r }, { p.X + r, y, p.Z - r }, PREVIEW_LINE_RADIUS, color);
		return;
	}
	XMFLOAT3 previous{ p.X + r, y, p.Z };
	for (int i = 1; i <= PREVIEW_RING_SEGMENTS; ++i) {
		const float angle = XM_2PI * i / PREVIEW_RING_SEGMENTS;
		const XMFLOAT3 next{ p.X + cosf(angle) * r, y, p.Z + sinf(angle) * r };
		ShapeDrawCylinder(previous, next, PREVIEW_LINE_RADIUS, color);
		previous = next;
	}
}

void SpearArm::Draw()
{
	const bool diving = m_Flying && m_Flight.Diving;
	const bool striking = m_Thrust.GetPhase() == SPEAR_THRUST_STRIKE;
	const VEC3 aim = m_Charging ? ArmCalcPitchDirection(m_Direction, RAISE_PITCH) : m_Direction;
	VEC3 direction = ArmCalcBlendDirection(GetRestDirection(), aim, m_Straighten);
	VEC3 weapon = ArmCalcBlendDirection(ArmCalcPitchDirection(GetForward(), CARRY_PITCH), aim, m_Straighten);
	BlendClipPose(direction, weapon);
	if (striking) weapon = m_StrikeDirection;
	if (diving) {
		weapon = { 0.0f, -1.0f, 0.0f };
		direction = Vec3Scale(Vec3Add(m_Direction, weapon), 0.70710678f);
	}
	const XMFLOAT4 color = GetColor(IsActive());
	const float drawScale = GetDrawScale();
	const float scale = MODEL_SCALE * drawScale;
	const VEC3 shoulder = GetDrawShoulder();
	const VEC3 hand = Vec3Add(shoulder, Vec3Scale(direction, ARM_LENGTH * scale));
	if (m_ArmModel >= 0) DrawPiece(m_ArmModel, shoulder, hand, ARM_LENGTH, scale, color);

	const float front = Lerp(SPEAR_FRONT * drawScale, fmaxf(SPEAR_FRONT * drawScale, SpearThrustCalc::REACH - ARM_LENGTH * scale), m_Extend);
	const VEC3 tip = Vec3Add(hand, Vec3Scale(weapon, front));
	const VEC3 head = Vec3Sub(tip, Vec3Scale(weapon, HEAD_LENGTH * drawScale));
	const VEC3 butt = Vec3Sub(tip, Vec3Scale(weapon, (SPEAR_FRONT + SPEAR_BACK) * drawScale));
	ShapeDrawCylinder({ butt.X, butt.Y, butt.Z }, { head.X, head.Y, head.Z }, SHAFT_RADIUS * drawScale, SHAFT_COLOR);
	ShapeDrawCylinder({ head.X, head.Y, head.Z }, { tip.X, tip.Y, tip.Z }, HEAD_RADIUS * drawScale, HEAD_COLOR);
	if (m_Charging) DrawPreview();
}

ARM_BODY_CLIP SpearArm::GetBodyClip() const
{
	ARM_BODY_CLIP clip;
	if (m_Flying) {
		clip.Active = true;
		clip.Kind = ATTACK_CLIP::KnuckleAirRush;
		clip.FullBody = true;
		clip.Time = FLIGHT_CLIP_TIME;
	}
	else if (m_Thrust.IsActive()) {
		const int stage = m_Thrust.GetStage();
		clip.Active = true;
		clip.Kind = THRUST_CLIPS[stage];
		clip.Time = ArmCalcClipTime(m_Thrust.GetPhase(), m_Thrust.GetTime(), m_Thrust.GetSeconds(), THRUST_CLIP_SECONDS[stage]);
	}
	return clip;
}

float SpearArm::GetMoveScale() const
{
	if (m_Flying) return 0.0f;
	return m_Charging ? CHARGE_MOVE_SCALE : 1.0f;
}

VEC3 SpearArm::GetRushVelocity() const
{
	return m_Lunging ? Vec3Scale(m_Direction, LUNGE_SPEED) : VEC3{};
}

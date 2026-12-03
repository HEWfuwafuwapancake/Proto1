#include "game/arm_strongest.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "game/camera.h"
#include "game/fighter.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "physics/playercalc.h"
#include "render/shape.h"
#include <math.h>

// 調整用の値
// 耐久はない（ArmManager::IsUnbreakable）。何回使っても壊れない。
// 吹き飛ばしの強さは、ハンマーの長押し（衝撃の 2.8）を基準に、巨大拳は 10 倍・叩きつけは 15 倍（管理者が決めた。2026-12-03）。
static constexpr float CAMERA_ASSIST = 0.6f; // 中間ロックの強さ（0〜1。ソフトロックの相手へカメラを寄せる。跳躍の間は 0）
static constexpr float BASE_POWER = 2.8f; // 吹き飛ばしの強さの基準（ハンマーの長押しの衝撃）
// ---- 単押し「異空間の巨大拳」 ----
static constexpr float WINDUP_SECONDS = 0.25f; // 押してから輪が開き、拳を撃つまでの秒
static constexpr float WINDUP_MOVE_SCALE = 0.3f; // 輪が開く間の歩く速さの倍率
static constexpr float RING_SIDE = 1.2f; // 輪の中心の、足元から押した手の側へのずれ
static constexpr float RING_BACK = 1.0f; // 輪の中心の、足元から後ろへのずれ
static constexpr float RING_UP = 2.4f; // 輪の中心の、足元からの高さ
static constexpr float RING_RADIUS = 1.3f; // 開き切った輪の半径（見た目だけ）
static constexpr float RING_OPEN_SECONDS = 0.15f; // 押してから輪が開き切るまでの秒（見た目だけ）
static constexpr float BIG_ARM_PEEK = 1.2f; // 撃つ前に輪から出てくる巨大な腕の長さ（見た目だけ）
static constexpr float AIM_DISTANCE = 4.0f; // 足元から終点までの固定の水平距離
static constexpr float AIM_HEIGHT = 1.0f; // 終点の足元からの高さ
static constexpr float FIST_SECONDS = 0.15f; // 拳が輪を出てから終点に着くまでの秒
static constexpr float FIST_HALF_WIDTH = 2.0f; // 拳の通り道の、進む向きの左右それぞれの幅
static constexpr float FIST_HALF_HEIGHT = 5.0f; // 拳の通り道の、線から上下それぞれの幅（計 10m）
static constexpr float FIST_DAMAGE = 45.0f;
static constexpr float FIST_POWER = BASE_POWER * 10.0f; // 28
static constexpr float FIST_UP = 0.36397f; // 前斜め上 20°（tan 20°）
static constexpr float FIST_RECOVER_SECONDS = 0.5f; // 撃ったあと動けない秒
static constexpr float FIST_SHAKE = 1.0f; // 当てたときに足す重い画ぶれ（当てた人と当てられた人）
// ---- 長押し「飛び込み叩きつけ」（跳躍は槍の長押しと同じ放物線。physics/spearcalc） ----
static constexpr float CHARGE_MOVE_SCALE = 0.3f; // 長押しの構えの間の歩く速さの倍率
static constexpr float SLAM_RADIUS = 3.0f; // 叩きつけの直撃の範囲（着地点の上 1m を中心にした球）
static constexpr float SLAM_HEIGHT = 1.0f;
static constexpr float SLAM_DAMAGE = 30.0f;
static constexpr float SLAM_POWER = BASE_POWER * 15.0f; // 42。直撃したらほぼ確実に場外
static constexpr float SLAM_UP = 0.6f; // 外向きに斜め上（約 31°）へ飛ばす
static constexpr float SLAM_RECOVER_SECONDS = 0.6f; // 両拳を地面につけたまま動けない秒
static constexpr float SLAM_SHAKE = 1.0f; // 叩きつけた人の画ぶれ
static constexpr float WAVE_SPEED = 25.0f; // 衝撃波が地面に沿って広がる速さ（m/秒）
static constexpr float WAVE_STUN_SECONDS = 1.0f; // 衝撃波が当たった瞬間からのスタンの秒
// ---- 見た目 ----
static constexpr XMFLOAT4 GOLD = { 1.0f, 0.8f, 0.3f, 1.0f }; // 腕の金色
static constexpr XMFLOAT4 GOLD_CORE = { 1.0f, 0.97f, 0.85f, 1.0f }; // 白を芯にした光
static constexpr XMFLOAT4 PORTAL_INSIDE = { 0.12f, 0.04f, 0.2f, 0.55f }; // 輪の中の異空間（半透明）
static constexpr XMFLOAT4 WAVE_COLOR = { 1.0f, 0.85f, 0.4f, 1.0f }; // 広がる衝撃波の輪
static constexpr PARTICLE_COLOR GOLD_TINT = { 1.0f, 0.85f, 0.4f, 1.0f }; // 粒の白金色
static constexpr PARTICLE_COLOR DARK_TINT = { 0.25f, 0.2f, 0.3f, 1.0f }; // 防がれたときの暗い火花
static constexpr float ARM_LENGTH = 0.55f; // 仮の腕の円柱の長さ
static constexpr float FIST_BOX = 0.24f; // 仮の腕の拳の箱の大きさ
static constexpr float BIG_ARM_RADIUS = 0.45f; // 巨大な腕の太さ（半径）
static constexpr float BIG_FIST_RADIUS = 0.9f; // 巨大な拳の大きさ（半径）
static constexpr int RING_BEADS = 24; // 輪を描く球の数
static constexpr float RING_BEAD_RADIUS = 0.08f;
static constexpr float RING_HITBOX_RADIUS = 0.08f; // F8 で輪の十字を描く太さ
static constexpr float LEAP_ARM_PITCH = XMConvertToRadians(70.0f); // 跳躍の間、両拳を振り上げる角度
static constexpr float PAIRED_ARM_RADIUS = 0.12f;
static constexpr float SLAM_FIST_FORWARD = 0.75f; // 両拳を足元より前の地面にそろえる
static constexpr float SLAM_POSE_SECONDS = 26.0f / 24.0f; // hammer_slam の振り下ろしが終わる姿勢
static constexpr int WAVE_SEGMENTS = 64; // 衝撃波の輪を描く円柱の数
static constexpr float WAVE_LINE_RADIUS = 0.12f;
static constexpr float WAVE_LIFT = 0.1f; // 衝撃波の輪の、叩きつけた地面からの高さ
static constexpr float PREVIEW_DOT_RADIUS = 0.09f;
static constexpr float PREVIEW_MARK_RADIUS = SLAM_RADIUS;
static constexpr float PREVIEW_LINE_RADIUS = 0.05f;
static constexpr int PREVIEW_RING_SEGMENTS = 24;
static constexpr XMFLOAT4 PREVIEW_OUT_COLOR{ 1.0f, 0.48f, 0.14f, 1.0f }; // 場外へ出るときの予測の色
static constexpr XMFLOAT4 DIVE_OUT_COLOR{ 1.0f, 0.13f, 0.13f, 1.0f };
static constexpr float DIVE_OUT_MARK_HALF = 0.55f;
static constexpr float STRAIGHTEN_SECONDS = 0.1f;
static constexpr float HIT_RUMBLE = 1.0f;
static constexpr float HIT_RUMBLE_SECONDS = 0.35f;

static XMFLOAT3 ToFloat3(const VEC3& v) { return { v.X, v.Y, v.Z }; }

StrongestArm::StrongestArm(int hand, const ARM_LINKS& links) : Arm(hand, links)
{
	Reset();
}

void StrongestArm::Reset()
{
	m_State = State::Idle;
	m_Time = 0.0f;
	m_Hits.Clear();
	m_Flight = {};
	m_FlightStep = {};
	m_Preview.Count = 0;
	m_WaveActive = false;
	m_WaveHits.Clear();
	m_Straighten = 0.0f;
}

VEC3 StrongestArm::GetFeet() const
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	return { feet.x, feet.y, feet.z };
}

VEC3 StrongestArm::GetRingCenter() const
{
	return StrongestCalcRingCenter(GetFeet(), GetForward(), GetHand(), RING_SIDE, RING_BACK, RING_UP);
}

VEC3 StrongestArm::GetLeapAim() const
{
	if (!GetCamera().IsFreeLook() || GetAimTarget() >= 0) return GetAim(false);
	const float yaw = GetPlayer().GetFreeAimYaw(GetCamera().GetYaw());
	return { sinf(yaw), 0.0f, cosf(yaw) };
}

void StrongestArm::HitTarget(int target, const VEC3& launch, float damage, float power, bool heavy)
{
	const bool guarded = GetFighters().IsGuarded(target, GetSlot());
	const VEC3 chest = GetFighters().GetBodyPoint(target, 0.55f);
	const VEC3 flat = StrongestCalcSteer({ launch.X, 0.0f, launch.Z }, {}, 0.0f);
	if (GetFighters().Launch(target, GetSlot(), launch, damage, power)) {
		// 白金色の閃光・重い画ぶれ（ヒットストップは Launch が強さから決める）。
		GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, chest, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		GetFighters().SpawnEffect(EFFECT_HIT_RING_LARGE, chest, flat, &GOLD_TINT);
		if (heavy) GetFighters().SpawnEffect(EFFECT_SHOCK_RING, GetFighters().GetBodyPoint(target, 0.0f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		GetFighters().AddShake(target, FIST_SHAKE);
		GetFighters().AddShake(GetSlot(), FIST_SHAKE);
		PlayHitSe(SE_LASER_PIERCE, target);
		Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
	}
	else if (guarded) {
		// 防がれたら暗い火花と音。
		GetFighters().SpawnEffect(EFFECT_HIT_SPARK_MEDIUM, chest, Vec3Scale(flat, -1.0f), &DARK_TINT);
		PlayHitSe(SE_ARM_GUARD, target);
	}
}

// 当たり判定の表示に、輪の縦と横の直径を細い十字で出す（輪は当たりを持たない。見た目だけ）。
void StrongestArm::ShowRing(const VEC3& center, const VEC3& facing, float radius) const
{
	if (radius <= 0.0f) return;
	const VEC3 flat = StrongestCalcSteer({ facing.X, 0.0f, facing.Z }, {}, 0.0f);
	const VEC3 side{ flat.Z * radius, 0.0f, -flat.X * radius };
	GetFighters().ShowHitCapsule({ Vec3Sub(center, side), Vec3Add(center, side), RING_HITBOX_RADIUS }, HITBOX_COLOR_RING);
	GetFighters().ShowHitCapsule({ { center.X, center.Y - radius, center.Z }, { center.X, center.Y + radius, center.Z }, RING_HITBOX_RADIUS }, HITBOX_COLOR_RING);
}

void StrongestArm::FireFist()
{
	const VEC3 start = GetRingCenter();
	const VEC3 feet = GetFeet();
	const int target = GetAimTarget();
	VEC3 aim = GetAim(false);
	if (target >= 0) aim = AreaCalcRadialDirection(feet, GetFighters().GetTarget(target, GetSlot()).Body, 0.0f, aim);
	const VEC3 end = StrongestCalcFistEnd(feet, aim, AIM_DISTANCE, AIM_HEIGHT);
	m_FistPath = { start, end, FIST_HALF_WIDTH, FIST_HALF_HEIGHT };
	m_Hits.Clear();
	m_State = State::Fist;
	m_Time = 0.0f;
	PlaySe(SE_LASER_CANNON);
	GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, start, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
}

void StrongestArm::UpdateFist(float dt)
{
	m_Time += dt;
	const float reach = fminf(1.0f, m_Time / FIST_SECONDS);
	const VEC3 line = Vec3Sub(m_FistPath.End, m_FistPath.Start);
	const VEC3 tip = Vec3Add(m_FistPath.Start, Vec3Scale(line, reach));
	VEC3 flat = StrongestCalcSteer({ line.X, 0.0f, line.Z }, {}, 0.0f);
	if (line.X == 0.0f && line.Z == 0.0f) flat = GetForward();
	GetFighters().ShowHitBox(m_FistPath.Start, tip, FIST_HALF_WIDTH * 2.0f, FIST_HALF_HEIGHT * 2.0f, HITBOX_COLOR_FIST); // 当たり判定の表示（見た目だけ）
	ShowRing(m_FistPath.Start, flat, RING_RADIUS);
	StrikePillars([&](const CAPSULE& body) { return StrongestCalcInFistPath(m_FistPath, reach, body); }, FIST_DAMAGE, flat);
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		if (!target.Available || !StrongestCalcInFistPath(m_FistPath, reach, target.Body) || !m_Hits.TryAdd(i)) continue;
		HitTarget(i, AreaCalcLaunchDirection(flat, FIST_UP), FIST_DAMAGE, FIST_POWER, true);
	}
	GetFighters().SpawnEffect(EFFECT_TRAIL, tip, flat, &GOLD_TINT);
	if (reach >= 1.0f) {
		// 終点の地面に衝撃の輪（空振りでも出す。見た目だけ）。
		GetFighters().SpawnEffect(EFFECT_SHOCK_RING, { m_FistPath.End.X, GetPlayer().GetPosition().y, m_FistPath.End.Z }, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		m_State = State::FistRecover;
		m_Time = 0.0f;
	}
}

void StrongestArm::StartLeap()
{
	m_LeapDirection = GetLeapAim();
	m_Flight = SpearCalcStartFlight(GetFeet(), m_LeapDirection);
	m_FlightStep = {};
	m_Preview.Count = 0;
	m_State = State::Leap;
	m_Time = 0.0f;
	PlaySe(SE_SPEAR_PULL);
	GetFighters().SpawnEffect(EFFECT_AIR_RING, GetFeet(), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
}

void StrongestArm::Slam(const VEC3& point)
{
	// 直撃：着地点のまわりの相手を、外向きの斜め上へほぼ確実に場外まで飛ばす。
	const SPHERE impact{ { point.X, point.Y + SLAM_HEIGHT, point.Z }, SLAM_RADIUS };
	GetFighters().ShowHitSphere(impact, HITBOX_COLOR_FIST); // 当たり判定の表示（見た目だけ）
	StrikePillars([&](const CAPSULE& body) { return CollisionSphereCapsule(impact, body).Hit; }, SLAM_DAMAGE, m_LeapDirection);
	m_Hits.Clear();
	m_WaveHits.Clear();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		if (!target.Available || !CollisionSphereCapsule(impact, target.Body).Hit || !m_Hits.TryAdd(i)) continue;
		m_WaveHits.TryAdd(i); // 直撃した相手には、衝撃波のスタンを重ねない
		HitTarget(i, AreaCalcRadialDirection(impact.Center, target.Body, SLAM_UP, m_LeapDirection), SLAM_DAMAGE, SLAM_POWER, true);
	}
	// 衝撃波：叩きつけた地点から地面に沿ってフィールド全体へ1回広がる。
	m_WaveActive = true;
	m_WaveCenter = point;
	m_WaveRadius = 0.0f;
	m_WaveMaxRadius = StrongestCalcWaveMaxRadius(GetStage().GetStage(), point);
	GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, point, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
	GetFighters().SpawnEffect(EFFECT_SHOCK_RING, point, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
	GetFighters().SpawnEffect(EFFECT_DUST_RING_LARGE, point, { 0.0f, 1.0f, 0.0f });
	GetFighters().AddShake(GetSlot(), SLAM_SHAKE);
	PlaySe(SE_HAMMER_HOLD);
	Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
	m_State = State::SlamRecover;
	m_Time = 0.0f;
}

void StrongestArm::UpdateWave(float dt)
{
	if (!m_WaveActive) return;
	const float before = m_WaveRadius;
	m_WaveRadius += WAVE_SPEED * dt;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		if (!target.Available) continue;
		const Fighter& fighter = GetFighters().GetFighter(i);
		const XMFLOAT3 feet = fighter.GetPosition();
		if (!StrongestCalcWaveReaches(m_WaveCenter, before, m_WaveRadius, { feet.x, feet.y, feet.z }, fighter.IsOnGround())) continue;
		if (!m_WaveHits.TryAdd(i)) continue;
		if (GetFighters().ApplyStatus(i, GetSlot(), STATUS_STUN, WAVE_STUN_SECONDS, 0.0f)) {
			GetFighters().SpawnEffect(EFFECT_DUST_RING, GetFighters().GetBodyPoint(i, 0.0f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
			PlayHitSe(SE_HAMMER_WAVE_HIT, i);
		}
	}
	if (m_WaveRadius >= m_WaveMaxRadius) m_WaveActive = false;
}

void StrongestArm::Update(const ARM_INPUT& input)
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	if (GetPlayer().DidRespawn()) Reset();
	switch (m_State) {
	case State::Idle:
		if (input.Tap) {
			m_State = State::Windup;
			m_Time = 0.0f;
			PlaySe(SE_ARM_HOLD);
		}
		else if (input.HoldStarted) {
			m_State = State::Charge;
			m_Time = 0.0f;
			m_LeapDirection = GetLeapAim();
			m_Preview = SpearCalcPredictFlight(GetStage().GetStage(), GetFeet(), m_LeapDirection, dt);
			PlaySe(SE_ARM_HOLD);
		}
		break;
	case State::Windup:
		m_Time += dt;
		ShowRing(GetRingCenter(), GetAim(false), RING_RADIUS * fminf(1.0f, m_Time / RING_OPEN_SECONDS));
		if (m_Time >= WINDUP_SECONDS) FireFist();
		break;
	case State::Fist:
		UpdateFist(dt);
		break;
	case State::FistRecover:
		m_Time += dt;
		if (m_Time >= FIST_RECOVER_SECONDS) m_State = State::Idle;
		break;
	case State::Charge:
		// 離すか、構え始めから2秒（長押しの共通の上限）で跳ぶ。押していないのに跳ばないまま終わったら、出さずにやめる。
		if (input.HoldTriggered && WillLockOtherHandOnHoldTrigger()) StartLeap();
		else if (input.HoldTriggered || !input.Pressed) {
			m_State = State::Idle;
			m_Preview.Count = 0;
		}
		else {
			m_LeapDirection = GetLeapAim();
			m_Preview = SpearCalcPredictFlight(GetStage().GetStage(), GetFeet(), m_LeapDirection, dt);
		}
		break;
	case State::Leap:
		// 着地したら叩きつける。場外へ出たり引っぱられたりしたら、叩きつけずにやめる。
		if (m_FlightStep.OnGround) Slam(m_FlightStep.Impact);
		else if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || GetPlayer().IsPulled()) {
			m_State = State::Idle;
			m_FlightStep = {};
		}
		break;
	case State::SlamRecover:
		m_Time += dt;
		if (m_Time >= SLAM_RECOVER_SECONDS) m_State = State::Idle;
		break;
	}
	UpdateWave(dt);
	const float speed = dt / STRAIGHTEN_SECONDS;
	m_Straighten = m_State == State::Idle ? fmaxf(0.0f, m_Straighten - speed) : fminf(1.0f, m_Straighten + speed);
}

bool StrongestArm::StepBodyMotion(PlayerBodyCalc& body, bool pressed, float dt)
{
	if (m_State != State::Leap) return false;
	if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || dt <= 0.0f) return true;
	if (pressed && !m_Flight.Diving) {
		SpearCalcStartDive(m_Flight);
		PlaySe(SE_SPEAR_THROW);
	}
	m_Flight.Feet = { body.GetX(), body.GetY(), body.GetZ() };
	m_FlightStep = SpearCalcStepFlight(m_Flight, GetStage().GetStage(), dt);
	body.SetPosition(m_Flight.Feet);
	body.SetVelocity(m_Flight.Velocity);
	body.SetOnGround(m_FlightStep.OnGround);
	return true;
}

void StrongestArm::DrawPreview() const
{
	if (m_State == State::Leap) {
		const VEC3 feet = GetFeet();
		float landingY = 0.0f;
		if (StrongestCalcFindDiveLanding(GetStage().GetStage(), feet, landingY)) {
			DrawLandingMark({ feet.X, landingY, feet.Z }, GOLD);
		}
		else {
			// 真下に床がなくても、自分の足元で赤い×を見られるようにする。
			const float r = DIVE_OUT_MARK_HALF;
			ShapeDrawCylinder({ feet.X - r, feet.Y, feet.Z - r }, { feet.X + r, feet.Y, feet.Z + r }, PREVIEW_LINE_RADIUS, DIVE_OUT_COLOR);
			ShapeDrawCylinder({ feet.X - r, feet.Y, feet.Z + r }, { feet.X + r, feet.Y, feet.Z - r }, PREVIEW_LINE_RADIUS, DIVE_OUT_COLOR);
		}
		return;
	}
	if (m_State != State::Charge || m_Preview.Count < 2) return;
	const XMFLOAT4 color = m_Preview.Landed ? GOLD : PREVIEW_OUT_COLOR;
	for (int i = 1; i < m_Preview.Count - 1; ++i) {
		const VEC3 p = m_Preview.Points[i];
		ShapeDrawSphere(ToFloat3(p), PREVIEW_DOT_RADIUS, color);
	}
	if (m_Preview.Landed) DrawLandingMark(m_Preview.Points[m_Preview.Count - 1], color);
}

void StrongestArm::DrawLandingMark(const VEC3& p, const XMFLOAT4& color) const
{
	const float y = p.Y + WAVE_LIFT;
	XMFLOAT3 previous{ p.X + PREVIEW_MARK_RADIUS, y, p.Z };
	for (int i = 1; i <= PREVIEW_RING_SEGMENTS; ++i) {
		const float angle = XM_2PI * i / PREVIEW_RING_SEGMENTS;
		const XMFLOAT3 next{ p.X + cosf(angle) * PREVIEW_MARK_RADIUS, y, p.Z + sinf(angle) * PREVIEW_MARK_RADIUS };
		ShapeDrawCylinder(previous, next, PREVIEW_LINE_RADIUS, color);
		previous = next;
	}
}

void StrongestArm::DrawWave() const
{
	// 広がる衝撃波：叩きつけた地面の高さに金色の輪（波が来るのを見てジャンプでよけられるように）。
	if (!m_WaveActive || m_WaveRadius <= 0.0f) return;
	const float y = m_WaveCenter.Y + WAVE_LIFT;
	XMFLOAT3 previous{ m_WaveCenter.X + m_WaveRadius, y, m_WaveCenter.Z };
	for (int i = 1; i <= WAVE_SEGMENTS; ++i) {
		const float angle = XM_2PI * i / WAVE_SEGMENTS;
		const XMFLOAT3 next{ m_WaveCenter.X + cosf(angle) * m_WaveRadius, y, m_WaveCenter.Z + sinf(angle) * m_WaveRadius };
		ShapeDrawCylinder(previous, next, WAVE_LINE_RADIUS, WAVE_COLOR);
		previous = next;
	}
}

void StrongestArm::DrawLeftover()
{
	DrawWave();
}

ARM_BODY_CLIP StrongestArm::GetBodyClip() const
{
	if (m_State != State::SlamRecover) return {};
	return { true, ATTACK_CLIP::HammerSlam, SLAM_POSE_SECONDS, true };
}

bool StrongestArm::DrawPairedPose(const VEC3& otherShoulder) const
{
	if (m_State != State::Leap && m_State != State::SlamRecover) return false;
	DrawPreview();
	const VEC3 shoulders[] = { GetDrawShoulder(), otherShoulder };
	const VEC3 side{ m_LeapDirection.Z, 0.0f, -m_LeapDirection.X };
	const VEC3 feet = GetFeet();
	const VEC3 fistCenter = Vec3Add(feet, Vec3Scale(m_LeapDirection, SLAM_FIST_FORWARD));
	for (int i = 0; i < 2; ++i) {
		VEC3 fist;
		if (m_State == State::SlamRecover || m_Flight.Diving) {
			const int hand = i == 0 ? GetHand() : 1 - GetHand();
			const float offset = (hand == 0 ? -0.5f : 0.5f) * FIST_BOX;
			fist = Vec3Add(fistCenter, Vec3Scale(side, offset));
			fist.Y = m_State == State::SlamRecover ? m_WaveCenter.Y + FIST_BOX * 0.5f : shoulders[i].Y - ARM_LENGTH;
		}
		else {
			fist = Vec3Add(shoulders[i], Vec3Scale(ArmCalcPitchDirection(m_LeapDirection, LEAP_ARM_PITCH), ARM_LENGTH));
		}
		ShapeDrawCylinder(ToFloat3(shoulders[i]), ToFloat3(fist), PAIRED_ARM_RADIUS, GOLD);
		ShapeDrawBox(ToFloat3(fist), { FIST_BOX, FIST_BOX, FIST_BOX }, GOLD_CORE);
	}
	return true;
}

void StrongestArm::Draw()
{
	DrawPreview();
	// 手元の仮の腕：金色の円柱と、白を芯にした拳の箱。
	const VEC3 aim = m_State == State::Charge ? ArmCalcPitchDirection(m_LeapDirection, LEAP_ARM_PITCH) : GetAim(false);
	const VEC3 direction = ArmCalcBlendDirection(GetRestDirection(), aim, m_Straighten);
	const VEC3 hand = DrawStubArm(direction, ARM_LENGTH, GOLD);
	ShapeDrawBox(ToFloat3(hand), { FIST_BOX, FIST_BOX, FIST_BOX }, GOLD_CORE);
	if (m_State != State::Windup && m_State != State::Fist && m_State != State::FistRecover) return;
	// 異空間の輪：押すと押した手の側の後ろに開き、撃ったあとの硬直で閉じる。
	float open = 1.0f;
	if (m_State == State::Windup) open = fminf(1.0f, m_Time / RING_OPEN_SECONDS);
	if (m_State == State::FistRecover) open = fmaxf(0.0f, 1.0f - m_Time / FIST_RECOVER_SECONDS);
	const VEC3 center = m_State == State::Windup ? GetRingCenter() : m_FistPath.Start;
	VEC3 facing = m_State == State::Windup ? GetAim(false) : Vec3Sub(m_FistPath.End, m_FistPath.Start);
	facing = StrongestCalcSteer({ facing.X, 0.0f, facing.Z }, {}, 0.0f);
	const VEC3 side{ facing.Z, 0.0f, -facing.X };
	const float radius = RING_RADIUS * open;
	if (radius > 0.0f) {
		ShapeDrawSphere(ToFloat3(center), radius * 0.85f, PORTAL_INSIDE);
		for (int i = 0; i < RING_BEADS; ++i) {
			const float angle = XM_2PI * static_cast<float>(i) / static_cast<float>(RING_BEADS);
			const VEC3 bead{ center.X + side.X * cosf(angle) * radius, center.Y + sinf(angle) * radius, center.Z + side.Z * cosf(angle) * radius };
			ShapeDrawSphere(ToFloat3(bead), RING_BEAD_RADIUS, (i % 2) == 0 ? GOLD_CORE : GOLD);
		}
	}
	// 巨大な腕：輪が開くと少し顔を出し、撃つと狙った点まで伸び、硬直で輪へ戻る。
	VEC3 tip = center;
	if (m_State == State::Windup) {
		const float emerge = fminf(1.0f, fmaxf(0.0f, (m_Time - RING_OPEN_SECONDS) / (WINDUP_SECONDS - RING_OPEN_SECONDS)));
		if (emerge <= 0.0f) return;
		tip = Vec3Add(center, Vec3Scale(facing, BIG_ARM_PEEK * emerge));
	}
	else {
		const float reach = m_State == State::Fist ? fminf(1.0f, m_Time / FIST_SECONDS) : open;
		if (reach <= 0.0f) return;
		tip = Vec3Add(m_FistPath.Start, Vec3Scale(Vec3Sub(m_FistPath.End, m_FistPath.Start), reach));
	}
	ShapeDrawCylinder(ToFloat3(center), ToFloat3(tip), BIG_ARM_RADIUS, GOLD);
	ShapeDrawSphere(ToFloat3(tip), BIG_FIST_RADIUS, GOLD_CORE);
}

float StrongestArm::GetCameraAssist() const
{
	return m_State == State::Leap ? 0.0f : CAMERA_ASSIST;
}

bool StrongestArm::IsActive() const
{
	return m_State != State::Idle;
}

bool StrongestArm::IsHolding() const
{
	return false;
}

bool StrongestArm::LocksOtherHand() const
{
	return m_State == State::Leap || m_State == State::SlamRecover;
}

bool StrongestArm::WillLockOtherHandOnHoldTrigger() const
{
	return m_State == State::Charge && !GetPlayer().IsPulled();
}

float StrongestArm::GetMoveScale() const
{
	if (m_State == State::Windup || m_State == State::Charge) return m_State == State::Windup ? WINDUP_MOVE_SCALE : CHARGE_MOVE_SCALE;
	if (m_State == State::Idle) return 1.0f;
	return 0.0f;
}

bool StrongestArm::BlocksJump() const
{
	return m_State == State::Fist || m_State == State::FistRecover || m_State == State::Leap || m_State == State::SlamRecover;
}

bool StrongestArm::BlocksDash() const
{
	return BlocksJump();
}

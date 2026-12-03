#include "game/arm_strongest.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "game/camera.h"
#include "game/fighter.h"
#include "game/fightermanager.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "physics/playercalc.h"
#include "render/shape.h"
#include <math.h>

// 調整用の値
// 耐久はない（ArmManager::IsUnbreakable）。何回使っても壊れない。
static constexpr float CAMERA_ASSIST = 0.6f; // 中間ロックの強さ（0〜1。ソフトロックの相手へカメラを寄せる）
// ---- 長押し「異空間の巨大拳」 ----
static constexpr float CHARGE_MOVE_SCALE = 0.3f; // 構えの間の歩く速さの倍率
static constexpr float RING_RIGHT = 1.2f; // 輪の中心の、足元から右へのずれ（左手でも右手でも右）
static constexpr float RING_BACK = 1.0f; // 輪の中心の、足元から後ろへのずれ
static constexpr float RING_UP = 2.4f; // 輪の中心の、足元からの高さ
static constexpr float RING_RADIUS = 1.3f; // 開き切った輪の半径（見た目だけ）
static constexpr float RING_OPEN_SECONDS = 0.3f; // 構え始めから輪が開き切るまでの秒（見た目だけ）
static constexpr float EMERGE_SECONDS = 0.4f; // 輪が開き切ってから大きな腕が出てくるまでの秒（見た目だけ）
static constexpr float AIM_DISTANCE = 15.0f; // ロックオンしていないとき、正面のこの距離を狙う
static constexpr float AIM_HEIGHT = 1.0f; // ロックオンしていないときに狙う点の、足元からの高さ
static constexpr float FIST_SECONDS = 0.15f; // 拳が輪を出てから終点に着くまでの秒
static constexpr float FIST_HALF_WIDTH = 2.0f; // 拳の通り道の、進む向きの左右それぞれの幅
static constexpr float FIST_HALF_HEIGHT = 5.0f; // 拳の通り道の、線から上下それぞれの幅（計 10m）
static constexpr float FIST_DAMAGE = 45.0f;
static constexpr float FIST_POWER = 100.0f; // 当てたらほぼ確実に場外になる強さ
static constexpr float FIST_UP = 0.36397f; // 前斜め上 20°（tan 20°）
static constexpr float FIST_RECOVER_SECONDS = 0.5f; // 撃ったあと動けない秒
static constexpr float FIST_SHAKE = 1.0f; // 当てたときに足す重い画ぶれ（当てた人と当てられた人）
// ---- 単押し「地砕き突進」（仮の仕様） ----
static constexpr float RUSH_SECONDS = 0.7f; // 突進する秒
static constexpr float RUSH_DISTANCE = 7.0f; // 突進で進む距離
static constexpr float RUSH_MAX_TURN = XMConvertToRadians(20.0f); // 始めの向きから左右に曲がれる角度
static constexpr float SHOCK_INTERVAL = 0.18f; // 地面から衝撃を出す間隔
static constexpr int SHOCK_COUNT = 3; // 衝撃の合計の回数
static constexpr float SHOCK_FORWARD = 1.0f; // 衝撃の中心の、足元から前への距離
static constexpr float SHOCK_HEIGHT = 1.0f; // 衝撃の球の中心の、足元からの高さ
static constexpr float SHOCK_RADIUS = 2.0f; // 衝撃の球の半径
static constexpr float RUSH_DAMAGE = 12.0f;
static constexpr float RUSH_POWER = 1.8f;
static constexpr float RUSH_UP = 0.46631f; // 前斜め上 25°（tan 25°）
static constexpr float RUSH_RECOVER_SECONDS = 0.15f; // 突進のあと、次の技を出せない秒
static constexpr float DIVE_SPEED = 40.0f; // 空中の単押しで地面へ急降下する速さ
static constexpr float DIVE_MAX_SECONDS = 3.0f; // 急降下がこの秒を過ぎても着地しなければやめる（場外へ落ちたとき）
// ---- 見た目 ----
static constexpr XMFLOAT4 GOLD = { 1.0f, 0.8f, 0.3f, 1.0f }; // 腕の金色
static constexpr XMFLOAT4 GOLD_CORE = { 1.0f, 0.97f, 0.85f, 1.0f }; // 白を芯にした光
static constexpr XMFLOAT4 PORTAL_INSIDE = { 0.12f, 0.04f, 0.2f, 0.55f }; // 輪の中の異空間（半透明）
static constexpr PARTICLE_COLOR GOLD_TINT = { 1.0f, 0.85f, 0.4f, 1.0f }; // 粒の白金色
static constexpr PARTICLE_COLOR DARK_TINT = { 0.25f, 0.2f, 0.3f, 1.0f }; // 防がれたときの暗い火花
static constexpr float ARM_LENGTH = 0.55f; // 仮の腕の円柱の長さ
static constexpr float FIST_BOX = 0.24f; // 仮の腕の拳の箱の大きさ
static constexpr float BIG_ARM_RADIUS = 0.45f; // 巨大な腕の太さ（半径）
static constexpr float BIG_ARM_PEEK = 1.2f; // 構えの間に輪から出てくる巨大な腕の長さ
static constexpr float BIG_FIST_RADIUS = 0.9f; // 巨大な拳の大きさ（半径）
static constexpr int RING_BEADS = 24; // 輪を描く球の数
static constexpr float RING_BEAD_RADIUS = 0.08f;
static constexpr float RING_HITBOX_RADIUS = 0.08f; // F8 で輪の十字を描く太さ
static constexpr float RUSH_ARM_PITCH = XMConvertToRadians(-55.0f); // 突進の間、拳を地面へ向ける角度
static constexpr float STRAIGHTEN_SECONDS = 0.1f;
static constexpr float HIT_RUMBLE = 1.0f;
static constexpr float HIT_RUMBLE_SECONDS = 0.35f;
static constexpr float SHOCK_SE_VOLUME = 0.6f;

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
	m_Straighten = 0.0f;
}

VEC3 StrongestArm::GetRingCenter() const
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	const VEC3 forward = GetForward();
	const VEC3 right{ forward.Z, 0.0f, -forward.X };
	return { feet.x + right.X * RING_RIGHT - forward.X * RING_BACK, feet.y + RING_UP, feet.z + right.Z * RING_RIGHT - forward.Z * RING_BACK };
}

VEC3 StrongestArm::GetMoveWish() const
{
	const ACTION_AXIS move = GetPlayer().GetMoveInput();
	const float yaw = GetCamera().GetYaw();
	return { cosf(yaw) * move.X + sinf(yaw) * move.Y, 0.0f, -sinf(yaw) * move.X + cosf(yaw) * move.Y };
}

void StrongestArm::StartRush()
{
	m_State = State::Rush;
	m_Time = 0.0f;
	m_RushBase = StrongestCalcSteer(GetAim(false), {}, 0.0f);
	m_RushDirection = m_RushBase;
	m_Hits.Clear();
	PlaySe(SE_KNUCKLE_HOLD);
	GetFighters().SpawnEffect(EFFECT_DUST_KICK, GetFighters().GetBodyPoint(GetSlot(), 0.05f), Vec3Scale(m_RushBase, -1.0f));
}

void StrongestArm::HitTarget(int target, const VEC3& flat, float up, float damage, float power, bool heavy)
{
	const bool guarded = GetFighters().IsGuarded(target, GetSlot());
	const VEC3 chest = GetFighters().GetBodyPoint(target, 0.55f);
	if (GetFighters().Launch(target, GetSlot(), AreaCalcLaunchDirection(flat, up), damage, power)) {
		if (heavy) {
			// 白金色の閃光・重い画ぶれ・地面を走る衝撃波（ヒットストップは Launch が強さから決める）。
			GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, chest, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
			GetFighters().SpawnEffect(EFFECT_HIT_RING_LARGE, chest, flat, &GOLD_TINT);
			GetFighters().SpawnEffect(EFFECT_SHOCK_RING, GetFighters().GetBodyPoint(target, 0.0f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
			GetFighters().AddShake(target, FIST_SHAKE);
			GetFighters().AddShake(GetSlot(), FIST_SHAKE);
			PlayHitSe(SE_LASER_PIERCE, target);
		}
		else PlayHitSe(SE_HAMMER_WAVE_HIT, target);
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

void StrongestArm::UpdateRush(float dt)
{
	const float before = m_Time;
	m_Time += dt;
	m_RushDirection = StrongestCalcSteer(m_RushBase, GetMoveWish(), RUSH_MAX_TURN);
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	const VEC3 center{ feet.x + m_RushDirection.X * SHOCK_FORWARD, feet.y + SHOCK_HEIGHT, feet.z + m_RushDirection.Z * SHOCK_FORWARD };
	const SPHERE shock{ center, SHOCK_RADIUS };
	GetFighters().ShowHitSphere(shock, HITBOX_COLOR_RUSH); // 当たり判定の表示（見た目だけ）
	GetPlayer().RequestGhosts(); // 突進の間は体の後ろに残像（見た目だけ）
	const int shocks = StrongestCalcCountShocks(before, m_Time, SHOCK_INTERVAL, SHOCK_COUNT);
	for (int s = 0; s < shocks; ++s) {
		const VEC3 ground{ center.X, feet.y, center.Z };
		GetFighters().SpawnEffect(EFFECT_DUST_RING_LARGE, ground, { 0.0f, 1.0f, 0.0f });
		GetFighters().SpawnEffect(EFFECT_SHOCK_RING, ground, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		PlaySe(SE_HAMMER_HOLD, SHOCK_SE_VOLUME);
		StrikePillars([&](const CAPSULE& body) { return CollisionSphereCapsule(shock, body).Hit; }, RUSH_DAMAGE, m_RushDirection);
		for (int i = 0; i < FIGHTER_COUNT; ++i) {
			const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
			if (!target.Available || !CollisionSphereCapsule(shock, target.Body).Hit || !m_Hits.TryAdd(i)) continue;
			HitTarget(i, m_RushDirection, RUSH_UP, RUSH_DAMAGE, RUSH_POWER, false);
		}
	}
	if (m_Time >= RUSH_SECONDS) {
		m_State = State::RushRecover;
		m_Time = 0.0f;
	}
}

void StrongestArm::FireFist()
{
	const VEC3 start = GetRingCenter();
	const int target = GetAimTarget();
	VEC3 end;
	if (target >= 0) end = GetFighters().GetBodyPoint(target, 0.5f);
	else {
		const XMFLOAT3 feet = GetPlayer().GetPosition();
		const VEC3 aim = GetAim(false);
		end = { feet.x + aim.X * AIM_DISTANCE, feet.y + AIM_HEIGHT, feet.z + aim.Z * AIM_DISTANCE };
	}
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
		HitTarget(i, flat, FIST_UP, FIST_DAMAGE, FIST_POWER, true);
	}
	GetFighters().SpawnEffect(EFFECT_TRAIL, tip, flat, &GOLD_TINT);
	if (reach >= 1.0f) {
		// 終点の地面に衝撃の輪（空振りでも出す。見た目だけ）。
		GetFighters().SpawnEffect(EFFECT_SHOCK_RING, { m_FistPath.End.X, GetPlayer().GetPosition().y, m_FistPath.End.Z }, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		m_State = State::FistRecover;
		m_Time = 0.0f;
	}
}

void StrongestArm::Update(const ARM_INPUT& input)
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	if (GetPlayer().DidRespawn()) Reset();
	switch (m_State) {
	case State::Idle:
		if (input.Tap) {
			if (GetPlayer().IsOnGround()) StartRush();
			else {
				// 空中は地面へ急降下してから突進する。
				m_State = State::Dive;
				m_Time = 0.0f;
				PlaySe(SE_SPEAR_THROW);
			}
		}
		else if (input.HoldStarted) {
			m_State = State::Charge;
			m_Time = 0.0f;
			PlaySe(SE_ARM_HOLD);
		}
		break;
	case State::Dive:
		m_Time += dt;
		if (GetPlayer().IsOnGround()) {
			GetFighters().SpawnEffect(EFFECT_DUST_RING_LARGE, GetFighters().GetBodyPoint(GetSlot(), 0.0f), { 0.0f, 1.0f, 0.0f });
			StartRush();
		}
		else if (m_Time >= DIVE_MAX_SECONDS) Reset();
		break;
	case State::Rush:
		UpdateRush(dt);
		break;
	case State::RushRecover:
		m_Time += dt;
		if (m_Time >= RUSH_RECOVER_SECONDS) Reset();
		break;
	case State::Charge:
		m_Time += dt;
		ShowRing(GetRingCenter(), GetAim(false), RING_RADIUS * fminf(1.0f, m_Time / RING_OPEN_SECONDS));
		// 離すか、構え始めから2秒（長押しの共通の上限）で撃つ。押していないのに撃たないまま終わったら、出さずにやめる。
		if (input.HoldTriggered) FireFist();
		else if (!input.Pressed) Reset();
		break;
	case State::Fist:
		UpdateFist(dt);
		break;
	case State::FistRecover:
		m_Time += dt;
		if (m_Time >= FIST_RECOVER_SECONDS) Reset();
		break;
	}
	const float speed = dt / STRAIGHTEN_SECONDS;
	m_Straighten = m_State == State::Idle ? fmaxf(0.0f, m_Straighten - speed) : fminf(1.0f, m_Straighten + speed);
}

bool StrongestArm::StepBodyMotion(PlayerBodyCalc& body, bool, float)
{
	// 急降下の間は真下へ速く落とす（着地・場外はふつうの体の計算に任せる）。
	if (m_State == State::Dive) body.SetVelocity({ 0.0f, -DIVE_SPEED, 0.0f });
	return false;
}

void StrongestArm::Draw()
{
	// 手元の仮の腕：金色の円柱と、白を芯にした拳の箱。
	VEC3 aim = GetAim(false);
	if (m_State == State::Rush || m_State == State::Dive) aim = ArmCalcPitchDirection(m_RushDirection, RUSH_ARM_PITCH);
	const VEC3 direction = ArmCalcBlendDirection(GetRestDirection(), aim, m_Straighten);
	const VEC3 hand = DrawStubArm(direction, ARM_LENGTH, GOLD);
	ShapeDrawBox(ToFloat3(hand), { FIST_BOX, FIST_BOX, FIST_BOX }, GOLD_CORE);
	if (m_State != State::Charge && m_State != State::Fist && m_State != State::FistRecover) return;
	// 異空間の輪：構えで開き、撃ったあとの硬直で閉じる。
	float open = 1.0f;
	if (m_State == State::Charge) open = fminf(1.0f, m_Time / RING_OPEN_SECONDS);
	if (m_State == State::FistRecover) open = fmaxf(0.0f, 1.0f - m_Time / FIST_RECOVER_SECONDS);
	const VEC3 center = m_State == State::Charge ? GetRingCenter() : m_FistPath.Start;
	VEC3 facing = m_State == State::Charge ? GetAim(false) : Vec3Sub(m_FistPath.End, m_FistPath.Start);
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
	// 巨大な腕：構えでは輪から少し顔を出し、撃つと狙った点まで伸び、硬直で輪へ戻る。
	VEC3 tip = center;
	if (m_State == State::Charge) {
		const float emerge = fminf(1.0f, fmaxf(0.0f, (m_Time - RING_OPEN_SECONDS) / EMERGE_SECONDS));
		tip = Vec3Add(center, Vec3Scale(facing, BIG_ARM_PEEK * emerge));
		if (emerge <= 0.0f) return;
	}
	else {
		const float reach = m_State == State::Fist ? fminf(1.0f, m_Time / FIST_SECONDS) : open;
		tip = Vec3Add(m_FistPath.Start, Vec3Scale(Vec3Sub(m_FistPath.End, m_FistPath.Start), reach));
		if (reach <= 0.0f) return;
	}
	ShapeDrawCylinder(ToFloat3(center), ToFloat3(tip), BIG_ARM_RADIUS, GOLD);
	ShapeDrawSphere(ToFloat3(tip), BIG_FIST_RADIUS, GOLD_CORE);
}

float StrongestArm::GetCameraAssist() const
{
	return CAMERA_ASSIST;
}

bool StrongestArm::IsActive() const
{
	return m_State != State::Idle;
}

bool StrongestArm::IsHolding() const
{
	return false;
}

float StrongestArm::GetMoveScale() const
{
	if (m_State == State::Charge) return CHARGE_MOVE_SCALE;
	if (m_State == State::Fist || m_State == State::FistRecover) return 0.0f;
	return 1.0f;
}

bool StrongestArm::BlocksJump() const
{
	return m_State == State::Fist || m_State == State::FistRecover;
}

bool StrongestArm::BlocksDash() const
{
	return m_State == State::Fist || m_State == State::FistRecover || m_State == State::Rush;
}

VEC3 StrongestArm::GetRushVelocity() const
{
	if (m_State != State::Rush) return {};
	return Vec3Scale(m_RushDirection, RUSH_DISTANCE / RUSH_SECONDS);
}

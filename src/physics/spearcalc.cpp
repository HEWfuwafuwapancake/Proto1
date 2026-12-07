#include "physics/spearcalc.h"
#include "physics/playercalc.h"

// 調整用の値
static constexpr float THRUST_SECONDS[SpearThrustCalc::STAGE_COUNT][SPEAR_THRUST_PHASE_COUNT] = {
	{ 0.12f, 0.10f, 0.18f },
	{ 0.08f, 0.10f, 0.18f },
	{ 0.12f, 0.12f, 0.18f },
};
static constexpr float AIR_THRUST_SECONDS[] = { 0.07f, 0.08f, 0.10f };
static constexpr SPEAR_THRUST_HIT BASE_HITS[] = {
	{ 4.0f, 0.45f, false, 0.35f }, { 4.0f, 0.45f, false, 0.55f }, { 7.0f, 1.4f, false, 2.2f }
};
static constexpr SPEAR_THRUST_HIT TIP_HITS[] = {
	{ 5.0f, 0.6f, true, 0.35f }, { 5.0f, 0.6f, true, 0.55f }, { 9.0f, 1.8f, true, 2.2f }
};
static constexpr SPEAR_THRUST_HIT AIR_BASE_HIT{ 4.0f, 0.65f, false, 0.65f };
static constexpr SPEAR_THRUST_HIT AIR_TIP_HIT{ 5.0f, 0.8f, true, 0.65f };
static constexpr float COMBO_WINDOW = 0.65f; // 硬直終了後の次段の受付時間。
static constexpr float FLIGHT_SPEED = 22.0f;
static constexpr float FLIGHT_RISE_SPEED = 20.0f;
static constexpr float FLIGHT_GRAVITY = 40.0f;
static constexpr float DIVE_SPEED = 42.0f;
static constexpr int CONTACT_SEARCH_STEPS = 12;
static constexpr int PREVIEW_SAMPLE_FRAMES = 4;

void SpearThrustCalc::Reset()
{
	m_Phase.Reset();
	m_Combo.Reset();
	m_Contacts.Clear();
	m_Stage = 0;
	m_Aerial = false;
	m_ContinueCombo = false;
}

void SpearThrustCalc::Start(bool grounded)
{
	if (!grounded) m_Combo.Reset();
	m_Stage = m_Combo.Start(STAGE_COUNT);
	m_Aerial = !grounded;
	m_ContinueCombo = grounded && !IsFinal();
	m_Phase.Start(SPEAR_THRUST_WINDUP);
	m_Contacts.Clear();
}

void SpearThrustCalc::BreakCombo()
{
	m_Combo.Reset();
	m_ContinueCombo = false;
}

ARM_PHASE_STEP SpearThrustCalc::Step(float dt)
{
	m_Combo.Step(dt);
	const ARM_PHASE_STEP step = m_Phase.Step(dt, GetSeconds(), SPEAR_THRUST_PHASE_COUNT);
	if (step.Entered == SPEAR_THRUST_RECOVER && m_ContinueCombo) {
		m_Combo.Open(GetSeconds()[SPEAR_THRUST_RECOVER] + COMBO_WINDOW);
	}
	if (step.Finished && m_ContinueCombo) m_Combo.Open(COMBO_WINDOW);
	return step;
}

bool SpearThrustCalc::CanTakeTap() const
{
	return !IsActive() || (GetPhase() == SPEAR_THRUST_RECOVER && m_Combo.IsOpen());
}

bool SpearThrustCalc::TryContact(int target, const VEC3& origin, const VEC3& direction, const CAPSULE& body, SPEAR_THRUST_HIT& hit)
{
	if (GetPhase() != SPEAR_THRUST_STRIKE || m_Contacts.Contains(target)) return false;
	const CAPSULE thrust{ origin, Vec3Add(origin, Vec3Scale(direction, REACH)), RADIUS };
	if (!CollisionCapsuleCapsule(thrust, body).Hit || !m_Contacts.TryAdd(target)) return false;
	hit = GetHit(origin, direction, body);
	return true;
}

SPEAR_THRUST_HIT SpearThrustCalc::GetHit(const VEC3& origin, const VEC3& direction, const CAPSULE& body) const
{
	const float start = Vec3Dot(Vec3Sub(body.Start, origin), direction);
	const float end = Vec3Dot(Vec3Sub(body.End, origin), direction);
	const float front = fminf(start, end) - body.Radius;
	const bool tip = front >= TIP_START;
	if (m_Aerial) return tip ? AIR_TIP_HIT : AIR_BASE_HIT;
	return tip ? TIP_HITS[m_Stage] : BASE_HITS[m_Stage];
}

float SpearThrustCalc::GetTipDamage() const
{
	return m_Aerial ? AIR_TIP_HIT.Damage : TIP_HITS[m_Stage].Damage;
}

const float* SpearThrustCalc::GetSeconds() const
{
	return m_Aerial ? AIR_THRUST_SECONDS : THRUST_SECONDS[m_Stage];
}

bool SpearCalcShouldStopLunge(const VEC3& origin, const VEC3& direction, const TENTACLE_TARGET* targets, int count)
{
	const CAPSULE reach{ origin, Vec3Add(origin, Vec3Scale(direction, SpearThrustCalc::TIP_START)), SpearThrustCalc::RADIUS };
	for (int i = 0; i < count; ++i) {
		if (targets[i].Available && CollisionCapsuleCapsule(reach, targets[i].Body).Hit) return true;
	}
	return false;
}

SPEAR_FLIGHT SpearCalcStartFlight(const VEC3& feet, const VEC3& direction, float speed)
{
	const float length = sqrtf(direction.X * direction.X + direction.Z * direction.Z);
	const VEC3 flat = length > 0.0f ? VEC3{ direction.X / length, 0.0f, direction.Z / length } : VEC3{ 0.0f, 0.0f, 1.0f };
	return { feet, Vec3Scale({ flat.X * FLIGHT_SPEED, FLIGHT_RISE_SPEED, flat.Z * FLIGHT_SPEED }, speed), false, speed };
}

void SpearCalcStartDive(SPEAR_FLIGHT& flight)
{
	flight.Diving = true;
	flight.Velocity = { 0.0f, -DIVE_SPEED, 0.0f };
}

// 体の軸は鉛直なので、下端を落下距離だけ伸ばすと通過した体全体になる。
static bool DiveTouches(const CAPSULE& body, float drop, const CAPSULE& target)
{
	const CAPSULE swept{ { body.Start.X, body.Start.Y - drop, body.Start.Z }, body.End, body.Radius };
	return CollisionCapsuleCapsule(swept, target).Hit;
}

static int FindDiveContact(const CAPSULE& body, const TENTACLE_TARGET* targets, int count, float& drop)
{
	int nearest = -1;
	for (int i = 0; i < count; ++i) {
		if (!targets[i].Available || !DiveTouches(body, drop, targets[i].Body)) continue;
		float near = 0.0f;
		float far = drop;
		for (int j = 0; j < CONTACT_SEARCH_STEPS; ++j) {
			const float middle = (near + far) * 0.5f;
			if (DiveTouches(body, middle, targets[i].Body)) far = middle;
			else near = middle;
		}
		drop = far;
		nearest = i;
	}
	return nearest;
}

// 落下が敵で止まったとき、足元とは別に敵のカプセル表面上の接触点を求める。
static VEC3 DiveImpact(const CAPSULE& body, const CAPSULE& target, float drop)
{
	const VEC3 offset{ 0.0f, -drop, 0.0f };
	VEC3 ownAxis, targetAxis;
	CollisionClosestPointsOfSegments(Vec3Add(body.Start, offset), Vec3Add(body.End, offset), target.Start, target.End, ownAxis, targetAxis);
	const VEC3 delta = Vec3Sub(ownAxis, targetAxis);
	const float length = Vec3Length(delta);
	return length > 0.0f ? Vec3Add(targetAxis, Vec3Scale(delta, target.Radius / length)) : targetAxis;
}

SPEAR_FLIGHT_STEP SpearCalcStepFlight(SPEAR_FLIGHT& flight, const STAGE& stage, float dt,
	const CAPSULE& body, const TENTACLE_TARGET* targets, int count)
{
	if (dt <= 0.0f) return {};
	const VEC3 from = flight.Feet;
	VEC3 next = from;
	if (!flight.Diving) {
		// 初速が speed 倍なら、重力を speed² 倍にすると同じ放物線を speed 倍の速さで進む。
		flight.Velocity.Y = PlayerCalcFall(flight.Velocity.Y, FLIGHT_GRAVITY * flight.Speed * flight.Speed, 0.0f, dt);
		StageCalcMoveBody(stage, from.X, from.Y, from.Z, flight.Velocity.X * dt, flight.Velocity.Z * dt, false, next.X, next.Z);
	}
	next.Y += flight.Velocity.Y * dt;
	float groundY = 0.0f;
	const bool landed = flight.Velocity.Y <= 0.0f && StageCalcFindLanding(stage, next.X, next.Z, from.Y, next.Y, groundY);
	if (landed) next.Y = groundY;
	if (flight.Diving && count > 0) {
		// 足場か下の場外線までを調べ、それより先に触れた敵がいればそこで止まる。
		float drop = fmaxf(0.0f, from.Y - fmaxf(next.Y, stage.OutY));
		const int target = FindDiveContact(body, targets, count, drop);
		if (target >= 0) {
			flight.Feet = { from.X, from.Y - drop, from.Z };
			const bool onGround = landed && flight.Feet.Y <= groundY;
			if (onGround) flight.Feet.Y = groundY;
			flight.Velocity = {};
			return { SPEAR_FLIGHT_EVENT::Impact, onGround, onGround ? flight.Feet : DiveImpact(body, targets[target].Body, drop) };
		}
	}
	flight.Feet = next;
	if (StageCalcIsRingOut(stage, next)) return { SPEAR_FLIGHT_EVENT::RingOut };
	if (!landed) return {};
	flight.Velocity = {};
	return { flight.Diving ? SPEAR_FLIGHT_EVENT::Impact : SPEAR_FLIGHT_EVENT::Landed, true, next };
}

SPEAR_PREVIEW SpearCalcPredictFlight(const STAGE& stage, const VEC3& feet, const VEC3& direction, float dt, float speed)
{
	SPEAR_PREVIEW preview;
	if (dt <= 0.0f) return preview;
	SPEAR_FLIGHT flight = SpearCalcStartFlight(feet, direction, speed);
	preview.Points[preview.Count++] = feet;
	for (int frame = 1; preview.Count < SPEAR_PREVIEW::POINT_MAX; ++frame) {
		const SPEAR_FLIGHT_STEP step = SpearCalcStepFlight(flight, stage, dt);
		const bool finished = step.Event != SPEAR_FLIGHT_EVENT::Moving;
		if (finished || frame % PREVIEW_SAMPLE_FRAMES == 0) preview.Points[preview.Count++] = flight.Feet;
		if (finished) {
			preview.Landed = step.Event == SPEAR_FLIGHT_EVENT::Landed;
			break;
		}
	}
	return preview;
}

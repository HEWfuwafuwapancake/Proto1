#include "physics/strongestcalc.h"
#include <cmath>

// 調整用の値
static constexpr float PICKUP_RADIUS = 0.9f; // 取れる球の半径（ふつうのカプセルより少し大きい）
static constexpr float PICKUP_CENTER_HEIGHT = 0.9f; // 取れる球の中心の、床からの高さ
static constexpr float SEARCH_STEP = 0.5f; // 中央に床がないとき、外へ探していく間隔（m）
static constexpr int SEARCH_ANGLES = 16; // 1周で調べる向きの数
static constexpr float PI = 3.14159265f;
// ---- 長押しの跳躍（高さ・速さ・距離は、相手を狙うようにする前の固定の放物線を 1/60 秒ずつ進めて測った値。2026-12-17） ----
static constexpr float LEAP_HEIGHT = 4.83f; // 跳び始めの足元から、必ず上がる高さ（m）
static constexpr float LEAP_CLEARANCE = 1.5f; // 高い所を狙うとき、着地する足元より上まで上がる高さ（m）
static constexpr float LEAP_SPEED = 24.7f; // 軌道に沿った平均の速さ（m/秒）
static constexpr float LEAP_MIN_SECONDS = 0.6f; // 跳んでいる時間の下限（至近の相手へすぐ当てられないように）
static constexpr float LEAP_FIXED_DISTANCE = 22.0f; // 場外からと、狙う相手がいないときの水平の距離（m）
static constexpr int LEAP_LENGTH_STEPS = 32; // 軌道の長さを測る刻みの数
static constexpr int LEAP_FRAME_MAX = 300; // 予測する長さの上限（フレーム）
static constexpr float LEAP_LAND_SINK = 0.001f; // 着地の時刻に足元を床よりわずかに下げる量（誤差で着地を逃さない）
static constexpr float LEAP_GHOST_PARTS = 5.0f; // 途中の姿を置くために、軌道を分ける数
static constexpr float AIM_LIFT = 0.1f; // 相手の足元の床を探し始める高さ（m）
static constexpr float AIM_LEVEL = 1.2f; // 手前の床と狙った床の高さの差が、これ以内なら手前に着地する（坂を含む）
static constexpr float AIM_SEARCH_STEP = 0.25f; // 相手の真下に床がないとき、中央へ向かって床を探す間隔（m）
static constexpr float AIM_INSET = 1.0f; // 見つけた床のふちから、さらに内側へ入れる距離（m）

VEC3 StrongestCalcFistPoint(const STRONGEST_FIST_PATH& path, float rate)
{
	return Vec3Add(path.Start, Vec3Scale(Vec3Sub(path.End, path.Start), fminf(1.0f, fmaxf(0.0f, rate))));
}

CAPSULE StrongestCalcFistCapsule(const STRONGEST_FIST_PATH& path, float before, float reach)
{
	return { StrongestCalcFistPoint(path, before), StrongestCalcFistPoint(path, reach), path.FistRadius };
}

CAPSULE StrongestCalcArmCapsule(const STRONGEST_FIST_PATH& path, float reach)
{
	return { path.Start, StrongestCalcFistPoint(path, reach), path.ArmRadius };
}

bool StrongestCalcHitsFist(const STRONGEST_FIST_PATH& path, float before, float reach, const CAPSULE& body)
{
	return CollisionCapsuleCapsule(StrongestCalcFistCapsule(path, before, reach), body).Hit
		|| CollisionCapsuleCapsule(StrongestCalcArmCapsule(path, reach), body).Hit;
}

VEC3 StrongestCalcSteer(const VEC3& base, const VEC3& wish, float maxAngle)
{
	const float baseYaw = atan2f(base.X, base.Z);
	float yaw = baseYaw;
	if (wish.X != 0.0f || wish.Z != 0.0f) {
		float diff = atan2f(wish.X, wish.Z) - baseYaw;
		while (diff > PI) diff -= 2.0f * PI;
		while (diff < -PI) diff += 2.0f * PI;
		yaw = baseYaw + fmaxf(-maxAngle, fminf(maxAngle, diff));
	}
	return { sinf(yaw), 0.0f, cosf(yaw) };
}

VEC3 StrongestCalcRingCenter(const VEC3& feet, const VEC3& forward, int hand, float side, float back, float up)
{
	// 右は向きを Y のまわりに -90°回した向き。左手なら反対側。
	const float sign = hand == 0 ? -1.0f : 1.0f;
	const VEC3 right{ forward.Z * sign, 0.0f, -forward.X * sign };
	return { feet.X + right.X * side - forward.X * back, feet.Y + up, feet.Z + right.Z * side - forward.Z * back };
}

VEC3 StrongestCalcFistEnd(const VEC3& feet, const VEC3& direction, float reach, float up)
{
	const VEC3 flat = StrongestCalcSteer(direction, {}, 0.0f);
	return { feet.X + flat.X * reach, feet.Y + up, feet.Z + flat.Z * reach };
}

// 相手の真下の床を探す。なければステージの中央へ向かって、最初に見つかる床のふちの少し内側を返す。
static bool FindAimGround(const STAGE& stage, const VEC3& target, VEC3& ground)
{
	ground = target;
	if (StageCalcFindLanding(stage, target.X, target.Z, target.Y + AIM_LIFT, stage.OutY, ground.Y)) return true;
	const VEC3 toCenter{ stage.CenterX - target.X, 0.0f, stage.CenterZ - target.Z };
	const float distance = Vec3Length(toCenter);
	if (distance <= 0.0f) return false;
	const VEC3 direction = Vec3Scale(toCenter, 1.0f / distance);
	for (float move = AIM_SEARCH_STEP; move <= distance; move += AIM_SEARCH_STEP) {
		ground = Vec3Add(target, Vec3Scale(direction, move));
		if (!StageCalcGroundHeight(stage, ground.X, ground.Z, ground.Y)) continue;
		VEC3 inner = Vec3Add(ground, Vec3Scale(direction, AIM_INSET));
		if (StageCalcGroundHeight(stage, inner.X, inner.Z, inner.Y)) ground = inner;
		return true;
	}
	return false;
}

bool StrongestCalcLeapLanding(const STAGE& stage, const VEC3& feet, const VEC3& target, float standoff, VEC3& landing, VEC3& aim)
{
	if (!FindAimGround(stage, target, aim)) return false;
	const VEC3 flat{ aim.X - feet.X, 0.0f, aim.Z - feet.Z };
	const float distance = Vec3Length(flat);
	landing = distance > standoff ? Vec3Sub(aim, Vec3Scale(flat, standoff / distance)) : VEC3{ feet.X, aim.Y, feet.Z };
	// 手前に同じくらいの高さの床がなければ（屋根のふちなど）、狙った床そのものへ着地する。
	float height = 0.0f;
	if (StageCalcFindLanding(stage, landing.X, landing.Z, aim.Y + AIM_LEVEL, aim.Y - AIM_LEVEL, height)
		&& fabsf(height - aim.Y) <= AIM_LEVEL) landing.Y = height;
	else landing = aim;
	return true;
}

STRONGEST_LEAP StrongestCalcPlanLeap(const VEC3& feet, const VEC3& landing)
{
	const VEC3 move = Vec3Sub(landing, feet);
	const float distance = sqrtf(move.X * move.X + move.Z * move.Z);
	const float up = fmaxf(LEAP_HEIGHT, move.Y + LEAP_CLEARANCE);
	// 頂点までの時間の割合は、上がる高さと下りる高さだけで決まる。
	const float rise = sqrtf(up) / (sqrtf(up) + sqrtf(up - move.Y));
	float length = 0.0f;
	float beforeY = 0.0f;
	for (int i = 1; i <= LEAP_LENGTH_STEPS; ++i) {
		const float fromTop = static_cast<float>(i) / LEAP_LENGTH_STEPS / rise - 1.0f;
		const float y = up * (1.0f - fromTop * fromTop);
		const float flat = distance / LEAP_LENGTH_STEPS;
		length += sqrtf(flat * flat + (y - beforeY) * (y - beforeY));
		beforeY = y;
	}
	STRONGEST_LEAP leap;
	leap.Feet = feet;
	leap.Seconds = fmaxf(LEAP_MIN_SECONDS, length / LEAP_SPEED);
	const float riseSeconds = rise * leap.Seconds;
	leap.Gravity = 2.0f * up / (riseSeconds * riseSeconds);
	leap.Velocity = { move.X / leap.Seconds, leap.Gravity * riseSeconds, move.Z / leap.Seconds };
	return leap;
}

STRONGEST_LEAP StrongestCalcFixedLeap(const VEC3& feet, const VEC3& direction)
{
	return StrongestCalcPlanLeap(feet, Vec3Add(feet, Vec3Scale(direction, LEAP_FIXED_DISTANCE)));
}

VEC3 StrongestCalcLeapVelocity(const STRONGEST_LEAP& leap)
{
	return { leap.Velocity.X, leap.Velocity.Y - leap.Gravity * leap.Time, leap.Velocity.Z };
}

SPEAR_FLIGHT_STEP StrongestCalcStepLeap(STRONGEST_LEAP& leap, const STAGE& stage, float dt)
{
	if (dt <= 0.0f) return {};
	// 狙った足元に着く時刻をまたぐフレームは、ちょうどその時刻で止めて、行き過ぎないようにする。
	const bool arrives = leap.Time < leap.Seconds && leap.Time + dt >= leap.Seconds;
	const float after = arrives ? leap.Seconds : leap.Time + dt;
	const float step = after - leap.Time;
	const VEC3 from = leap.Feet;
	VEC3 next = from;
	StageCalcMoveBody(stage, from.X, from.Y, from.Z, leap.Velocity.X * step, leap.Velocity.Z * step, false, next.X, next.Z);
	const float moveY = leap.Velocity.Y * step - 0.5f * leap.Gravity * (after * after - leap.Time * leap.Time);
	next.Y += moveY - (arrives ? LEAP_LAND_SINK : 0.0f);
	leap.Time = after;
	float groundY = 0.0f;
	const bool landed = moveY <= 0.0f && StageCalcFindLanding(stage, next.X, next.Z, from.Y, next.Y, groundY);
	if (landed) next.Y = groundY;
	leap.Feet = next;
	if (StageCalcIsRingOut(stage, next)) return { SPEAR_FLIGHT_EVENT::RingOut };
	if (!landed) return {};
	return { SPEAR_FLIGHT_EVENT::Landed, true, next };
}

STRONGEST_LEAP_GUIDE StrongestCalcPredictLeap(const STRONGEST_LEAP& leap, const STAGE& stage, float dt)
{
	STRONGEST_LEAP_GUIDE guide;
	VEC3 points[LEAP_FRAME_MAX + 1];
	float lengths[LEAP_FRAME_MAX + 1];
	points[0] = leap.Feet;
	lengths[0] = 0.0f;
	int last = 0;
	STRONGEST_LEAP moving = leap;
	while (last < LEAP_FRAME_MAX) {
		const SPEAR_FLIGHT_STEP step = StrongestCalcStepLeap(moving, stage, dt);
		++last;
		points[last] = moving.Feet;
		lengths[last] = lengths[last - 1] + Vec3Length(Vec3Sub(points[last], points[last - 1]));
		if (step.Event == SPEAR_FLIGHT_EVENT::Moving) continue;
		guide.Landed = step.Event == SPEAR_FLIGHT_EVENT::Landed;
		break;
	}
	guide.Landing = points[last];
	guide.Seconds = dt * static_cast<float>(last);
	// 始点からの道のりが distance の点。
	const auto pointAt = [&](float distance) {
		int i = 1;
		while (i < last && lengths[i] < distance) ++i;
		const float part = lengths[i] - lengths[i - 1];
		const float rate = part > 0.0f ? fminf(1.0f, (distance - lengths[i - 1]) / part) : 0.0f;
		return Vec3Add(points[i - 1], Vec3Scale(Vec3Sub(points[i], points[i - 1]), rate));
	};
	const float length = lengths[last];
	for (int i = 0; i < STRONGEST_LEAP_GUIDE::DOT_COUNT; ++i) {
		guide.Dots[i] = pointAt(length * static_cast<float>(i + 1) / static_cast<float>(STRONGEST_LEAP_GUIDE::DOT_COUNT + 1));
	}
	for (int i = 0; i < STRONGEST_LEAP_GUIDE::GHOST_COUNT; ++i) {
		guide.Ghosts[i] = pointAt(length * static_cast<float>(i + 2) / LEAP_GHOST_PARTS);
	}
	return guide;
}

static float FlatDistance(const VEC3& a, const VEC3& b)
{
	const float dx = a.X - b.X;
	const float dz = a.Z - b.Z;
	return sqrtf(dx * dx + dz * dz);
}

bool StrongestCalcWaveReaches(const VEC3& center, float before, float after, const VEC3& previousFeet, const VEC3& feet, bool onGround)
{
	// 前のフレームは波の外、今のフレームは波の内側なら、その間に波の先が通過した。
	return onGround && FlatDistance(previousFeet, center) > before && FlatDistance(feet, center) <= after;
}

float StrongestCalcWaveMaxRadius(const STAGE& stage, const VEC3& center)
{
	const float dx = fabsf(center.X - stage.CenterX) + stage.HalfWidth;
	const float dz = fabsf(center.Z - stage.CenterZ) + stage.HalfDepth;
	return sqrtf(dx * dx + dz * dz);
}

VEC3 StrongestCalcSpawnPoint(const STAGE& stage)
{
	float height = 0.0f;
	if (StageCalcGroundHeight(stage, stage.CenterX, stage.CenterZ, height)) return { stage.CenterX, height, stage.CenterZ };
	// 中央に床がなければ、中央から外へ少しずつ輪を広げ、最初に見つかった床に置く。
	const float maxRadius = fmaxf(stage.HalfWidth, stage.HalfDepth);
	for (float radius = SEARCH_STEP; radius <= maxRadius; radius += SEARCH_STEP) {
		for (int i = 0; i < SEARCH_ANGLES; ++i) {
			const float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(SEARCH_ANGLES);
			const float x = stage.CenterX + sinf(angle) * radius;
			const float z = stage.CenterZ + cosf(angle) * radius;
			if (StageCalcGroundHeight(stage, x, z, height)) return { x, height, z };
		}
	}
	return { stage.CenterX, stage.TopY, stage.CenterZ };
}

void StrongestCapsuleCalc::Reset()
{
	m_IntroFrame = 0;
	m_Position = {};
	m_Active = false;
}

bool StrongestCapsuleCalc::Step(const STAGE& stage, int remainingSeconds, bool held)
{
	if (m_Active || held || remainingSeconds > SPAWN_REMAINING_SECONDS) return false;
	m_Active = true;
	m_Position = StrongestCalcSpawnPoint(stage);
	return true;
}

bool StrongestCapsuleCalc::IsTouching(const CAPSULE& body) const
{
	if (!m_Active || GetIntroFrame()) return false;
	VEC3 center = m_Position;
	center.Y += PICKUP_CENTER_HEIGHT;
	return CollisionSphereCapsule({ center, PICKUP_RADIUS }, body).Hit;
}

bool StrongestCapsuleCalc::StepIntro(const STAGE& stage, int remainingSeconds)
{
	if (m_IntroFrame > INTRO_FRAMES) return false;
	if (m_IntroFrame == 0 && !Step(stage, remainingSeconds, false)) return false;
	return ++m_IntroFrame <= INTRO_FRAMES;
}

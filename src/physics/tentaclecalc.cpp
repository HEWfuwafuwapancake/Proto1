#include "physics/tentaclecalc.h"
#include "physics/grapplecalc.h"
#include <algorithm>

// 調整用の値
static constexpr float AIM_MIN_LENGTH = 0.00001f; // 水平の向きを決められる最小の長さ
static constexpr float DRAW_MIN_LENGTH = 0.00001f; // 描画の方向を決められる最小の長さ
static constexpr float WIGGLE_PI = 3.14159265358979323846f;
static constexpr float WIGGLE_VERTICAL_SCALE = 0.5f;
static constexpr float AXIS_VERTICAL_THRESHOLD = 0.9f; // 補助軸を切り替える垂直成分

static constexpr float SPIN_DEPLOY_SECONDS = 0.12f;
static constexpr float SPIN_RETRACT_SECONDS = 0.15f;
static constexpr float GRIP_REST = 0.38f; // 待機中は少し開く
static constexpr float GRIP_CLOSE_RATE = 32.0f;
static constexpr float GRIP_OPEN_RATE = 23.0f;
static constexpr float GRIP_REST_RATE = 12.0f;

float TentacleCalcSpinReach(float reach, bool deploying, float dt)
{
	return deploying ? fminf(1.0f, reach + dt / SPIN_DEPLOY_SECONDS)
		: fmaxf(0.0f, reach - dt / SPIN_RETRACT_SECONDS);
}

float TentacleCalcGrip(float opening, TENTACLE_STATE state, bool spinning, float dt)
{
	const bool gripping = state == TENTACLE_HOLDING || state == TENTACLE_PULLING;
	const bool resting = state == TENTACLE_IDLE && !spinning;
	const float target = gripping ? 0.0f : (resting ? GRIP_REST : 1.0f);
	const float rate = gripping ? GRIP_CLOSE_RATE : (resting ? GRIP_REST_RATE : GRIP_OPEN_RATE);
	return target + (opening - target) * expf(-rate * dt);
}

float TentacleCalcLinkEnd(float length, float pitch, int linksAfter)
{
	return 1.0f - (linksAfter * pitch) / length;
}

static VEC3 Cross(const VEC3& a, const VEC3& b)
{
	return { a.Y * b.Z - a.Z * b.Y, a.Z * b.X - a.X * b.Z, a.X * b.Y - a.Y * b.X };
}

static VEC3 Unit(const VEC3& v)
{
	return Vec3Scale(v, 1.0f / Vec3Length(v));
}

VEC3 TentacleCalcWigglePoint(const VEC3& origin, const VEC3& tip, float s,
	float phase, float amplitude, float waves)
{
	if (s <= 0.0f) return origin;
	if (s >= 1.0f) return tip;
	const VEC3 delta = Vec3Sub(tip, origin);
	if (Vec3Length(delta) < DRAW_MIN_LENGTH) return origin;
	const VEC3 direction = Unit(delta);
	VEC3 side = Cross(direction, { 0, 1, 0 });
	if (Vec3Length(side) < DRAW_MIN_LENGTH) side = Cross(direction, { 0, 0, 1 });
	side = Unit(side);
	const VEC3 vertical = Unit(Cross(side, direction));
	const float envelope = amplitude * sinf(WIGGLE_PI * s);
	const float wave = 2.0f * WIGGLE_PI * waves * s - phase;
	return Vec3Add(Vec3Add(origin, Vec3Scale(delta, s)),
		Vec3Add(Vec3Scale(side, envelope * sinf(wave)),
			Vec3Scale(vertical, envelope * WIGGLE_VERTICAL_SCALE * cosf(wave))));
}

void TentacleBendCalc::Reset()
{
	for (VEC3& offset : m_Offsets) offset = {};
}

void TentacleBendCalc::Step(const VEC3 (&targets)[POINT_COUNT], const float (&rates)[POINT_COUNT], float dt)
{
	if (dt <= 0.0f) return;
	for (int i = 0; i < POINT_COUNT; ++i) {
		m_Offsets[i] = Vec3Add(m_Offsets[i], Vec3Scale(Vec3Sub(targets[i], m_Offsets[i]), std::min(1.0f, rates[i] * dt)));
	}
}

VEC3 TentacleBendCalc::GetOffset(int index) const
{
	return index >= 0 && index < POINT_COUNT ? m_Offsets[index] : VEC3{};
}

VEC3 TentacleBendCalc::GetOffsetAt(float s) const
{
	// 付け根（0）・途中の点・先端（0）を等間隔に並べ、その区間の前後4点で曲線を求める。
	constexpr int KNOTS = POINT_COUNT + 2;
	const float position = std::max(0.0f, std::min(1.0f, s)) * (KNOTS - 1);
	const int segment = std::min(KNOTS - 2, (int)position);
	const float t = position - segment;
	const auto knot = [this](int index) { return GetOffset(index - 1); }; // 0 と KNOTS - 1 は範囲外なので 0
	const bool hasBefore = segment > 0;
	const bool hasAfter = segment + 2 < KNOTS;
	return Vec3CatmullRom(knot(segment - 1), knot(segment), knot(segment + 1), knot(segment + 2),
		hasBefore ? 1.0f : 0.0f, 1.0f, hasAfter ? 1.0f : 0.0f, t);
}

TENTACLE_PIECE_AXES TentacleCalcPieceAxes(const VEC3& start, const VEC3& end, const VEC3& down)
{
	VEC3 direction = Vec3Sub(end, start);
	direction = Vec3Length(direction) < DRAW_MIN_LENGTH ? VEC3{ 0, 0, 1 } : Unit(direction);
	const VEC3 y = Vec3Scale(direction, -1.0f);
	VEC3 normal = Vec3Sub(down, Vec3Scale(y, Vec3Dot(down, y)));
	if (Vec3Length(normal) < DRAW_MIN_LENGTH) {
		const VEC3 helper = fabsf(y.Y) < AXIS_VERTICAL_THRESHOLD ? VEC3{ 0, -1, 0 } : VEC3{ 0, 0, 1 };
		normal = Vec3Sub(helper, Vec3Scale(y, Vec3Dot(helper, y)));
	}
	// モデルの X は左右の違いがある向き（片手用）なので横に、左右対称な Z を縦にする。
	const VEC3 z = Vec3Scale(Unit(normal), -1.0f);
	const VEC3 x = Unit(Cross(y, z));
	return { x, y, Unit(Cross(x, y)) };
}

static VEC3 MoveTowards(const VEC3& from, const VEC3& to, float distance)
{
	const VEC3 delta = Vec3Sub(to, from);
	const float length = Vec3Length(delta);
	return length <= distance || length < 0.00001f ? to : Vec3Add(from, Vec3Scale(delta, distance / length));
}

void TentacleCalc::Reset()
{
	*this = {};
	m_Target = -1;
}

VEC3 TentacleCalcAim(const VEC3& origin, const VEC3& target, bool hasTarget, const VEC3& fallback)
{
	VEC3 direction = hasTarget ? VEC3{ target.X - origin.X, 0.0f, target.Z - origin.Z }
		: VEC3{ fallback.X, 0.0f, fallback.Z };
	float length = Vec3Length(direction);
	if (length < AIM_MIN_LENGTH) {
		direction = { fallback.X, 0.0f, fallback.Z };
		length = Vec3Length(direction);
	}
	return length < AIM_MIN_LENGTH ? VEC3{ 0.0f, 0.0f, 1.0f } : Vec3Scale(direction, 1.0f / length);
}

float TentacleCalc::GetExtendRatio(const TENTACLE_PARAMS& params) const
{
	if (m_State != TENTACLE_EXTENDING || params.MaxLength <= 0.0f) return 0.0f;
	const float ratio = m_Length / params.MaxLength;
	return ratio < 0.0f ? 0.0f : (ratio > 1.0f ? 1.0f : ratio);
}

VEC3 TentacleCalcClip(const VEC3& from, const VEC3& to, const STAGE& stage, float radius, float halfHeight)
{
	// 物の大きさだけ箱を広げ、中心の線分が最初に箱へ入る位置で止める。
	const float lo[3] = { stage.CenterX - stage.HalfWidth - radius, stage.TopY - stage.Thickness - halfHeight,
		stage.CenterZ - stage.HalfDepth - radius };
	const float hi[3] = { stage.CenterX + stage.HalfWidth + radius, stage.TopY + halfHeight,
		stage.CenterZ + stage.HalfDepth + radius };
	const float a[3] = { from.X, from.Y, from.Z };
	const VEC3 delta = Vec3Sub(to, from);
	const float d[3] = { delta.X, delta.Y, delta.Z };
	float enter = 0.0f, leave = 1.0f;
	for (int axis = 0; axis < 3; ++axis) {
		if (fabsf(d[axis]) < 0.000001f) {
			if (a[axis] < lo[axis] || a[axis] > hi[axis]) return to;
		}
		else {
			float nearTime = (lo[axis] - a[axis]) / d[axis];
			float farTime = (hi[axis] - a[axis]) / d[axis];
			if (nearTime > farTime) std::swap(nearTime, farTime);
			enter = (std::max)(enter, nearTime);
			leave = (std::min)(leave, farTime);
			if (enter > leave) return to;
		}
	}
	// 境界から外向きに離れる移動は妨げない。
	if (leave <= 0.0f) return to;
	const float length = Vec3Length(delta);
	const float t = (std::max)(0.0f, enter - (length > 0.0f ? 0.001f / length : 0.0f));
	return Vec3Add(from, Vec3Scale(delta, t));
}

TENTACLE_EVENT TentacleCalc::Step(const VEC3& origin, const VEC3& aim,
	const VEC3& holdPosition, bool trigger, bool cancel, float dt, const TENTACLE_PARAMS& params,
	const TENTACLE_TARGET* targets, int count, const STAGE& stage, const STAGE_GRIP* grip, bool canAnchor)
{
	TENTACLE_EVENT event{ -1, -1, false, false, false };
	if (cancel) {
		event.Released = m_Target;
		event.PullEnded = m_State == TENTACLE_PULLING;
		Reset();
		m_Tip = origin;
		return event;
	}
	if (dt <= 0.0f) return event;
	if (m_State == TENTACLE_IDLE) {
		m_Tip = origin;
		if (!trigger) return event;
		const float length = Vec3Length(aim);
		if (length < 0.00001f) return event;
		m_Direction = Vec3Scale(aim, 1.0f / length);
		m_Length = 0.0f;
		m_Hits.Clear();
		m_State = TENTACLE_EXTENDING;
		m_CanAnchor = canAnchor;
		m_HasGrip = grip != nullptr;
		if (m_HasGrip) {
			m_Grip = *grip;
			m_GripDistance = Vec3Length(Vec3Sub(grip->Point, origin));
		}
	}
	else if (m_State == TENTACLE_PULLING) {
		if (trigger) {
			event.PullEnded = true;
			m_State = TENTACLE_RETURNING;
		}
		return event;
	}
	else if (m_State == TENTACLE_HOLDING) {
		m_HoldTime += dt;
		const bool autoThrow = params.ThrowSeconds > 0.0f && m_HoldTime >= params.ThrowSeconds;
		if (trigger || autoThrow || m_HoldTime >= params.HoldSeconds) {
			event.Released = m_Target;
			event.Throw = trigger || autoThrow;
			m_Target = -1;
			m_State = TENTACLE_RETURNING;
			return event;
		}
		const CAPSULE& body = targets[m_Target].Body;
		const float halfHeight = Vec3Length(Vec3Sub(body.End, body.Start)) * 0.5f + body.Radius;
		m_Tip = TentacleCalcClip(m_Tip, MoveTowards(m_Tip, holdPosition, params.ReturnSpeed * dt),
			stage, body.Radius, halfHeight);
		return event;
	}
	if (m_State == TENTACLE_RETURNING) {
		m_Tip = MoveTowards(m_Tip, origin, params.ReturnSpeed * dt);
		if (Vec3LengthSq(Vec3Sub(m_Tip, origin)) < 0.000001f) Reset();
		return event;
	}

	const float maxLength = m_HasGrip ? m_GripDistance : params.MaxLength;
	m_Length = (std::min)(maxLength, m_Length + params.ExtendSpeed * dt);
	const VEC3 desired = Vec3Add(origin, Vec3Scale(m_Direction, m_Length));
	const VEC3 end = TentacleCalcClip(origin, desired, stage, params.Radius, params.Radius);
	// 腕全体を調べるので、一度に大きく伸びても敵を飛び越えない。
	const CAPSULE reach{ origin, end, params.Radius };
	float firstTime = 2.0f;
	int first = -1;
	for (int i = 0; i < count; ++i) {
		if (!targets[i].Available || m_Hits.Contains(i)
			|| !CollisionCapsuleCapsule(reach, targets[i].Body).Hit) continue;
		// 最初の接触位置を二分探索し、配列の順番ではなく手前を選ぶ。
		float low = 0.0f, high = 1.0f;
		for (int step = 0; step < 20; ++step) {
			const float mid = (low + high) * 0.5f;
			const CAPSULE partial{ origin, Vec3Add(origin, Vec3Scale(Vec3Sub(end, origin), mid)), params.Radius };
			if (CollisionCapsuleCapsule(partial, targets[i].Body).Hit) high = mid;
			else low = mid;
		}
		if (high < firstTime) { firstTime = high; first = i; }
	}
	m_Tip = end;
	if (first >= 0 && m_Hits.TryAdd(first)) {
		m_Target = first;
		m_HoldTime = 0.0f;
		m_State = TENTACLE_HOLDING;
		m_Tip = Vec3Scale(Vec3Add(targets[first].Body.Start, targets[first].Body.End), 0.5f);
		event.Grabbed = first;
	}
	else if (Vec3LengthSq(Vec3Sub(end, desired)) > 0.000001f) {
		// 浮島の横のふちに当たったら付き、上の面に当たっただけなら戻る。
		if (!m_CanAnchor || StageCalcIsOnPlatform(stage, end.X, end.Z)) m_State = TENTACLE_RETURNING;
		else Anchor(end, StageCalcIslandSurface(stage), event);
	}
	else if (m_Length >= maxLength) {
		if (m_HasGrip) Anchor(m_Grip.Point, m_Grip.Surface, event);
		else m_State = TENTACLE_RETURNING;
	}
	return event;
}

bool TentacleCalcCanAnchor(bool freeLook, bool onGround, const STAGE& stage, float x, float z)
{
	return freeLook || (!onGround && !StageCalcIsOnPlatform(stage, x, z));
}

void TentacleCalc::Anchor(const VEC3& point, const STAGE_PLATFORM& surface, TENTACLE_EVENT& event)
{
	m_Tip = point;
	m_Surface = surface;
	m_PullTime = 0.0f;
	m_State = TENTACLE_PULLING;
	event.Anchored = true;
}

TENTACLE_PULL TentacleCalc::StepPull(VEC3& center, const TENTACLE_PULL_PARAMS& params, float dt)
{
	TENTACLE_PULL pull{ false, false };
	if (m_State != TENTACLE_PULLING || dt <= 0.0f) return pull;
	// 残っている時間までだけ進め、長いフレームでも制限時間を越えて引っぱらない。
	const float pullDt = (std::min)(dt, (std::max)(0.0f, params.MaxSeconds - m_PullTime));
	m_PullTime += pullDt;
	pull.Arrived = GrappleCalcPull(center, m_Tip, params.Speed, params.ArriveDistance, pullDt);
	if (pull.Arrived || m_PullTime >= params.MaxSeconds) {
		pull.Ended = true;
		m_State = TENTACLE_RETURNING;
	}
	return pull;
}

void TentacleCalc::ReleasePull()
{
	if (m_State == TENTACLE_PULLING) m_State = TENTACLE_RETURNING;
}

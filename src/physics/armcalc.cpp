#include "physics/armcalc.h"

static constexpr float PUNCH_SWEEP = 0.42f; // 引きから打点までの弧の深さ

VEC3 ArmCalcPunchDirection(const VEC3& pose, const VEC3& aim, int hook, float reach)
{
	const float sweep = PUNCH_SWEEP * 4.0f * reach * (1.0f - reach);
	const VEC3 side{ aim.Z, 0.0f, -aim.X };
	const VEC3 arc = hook ? Vec3Scale(side, hook * sweep) : VEC3{ 0.0f, -sweep, 0.0f };
	const VEC3 mixed = Vec3Add(Vec3Add(Vec3Scale(pose, 1.0f - reach), Vec3Scale(aim, reach)), arc);
	const float length = Vec3Length(mixed);
	return length > 0.00001f ? Vec3Scale(mixed, 1.0f / length) : aim;
}

int ArmCalcSelect(int number, const bool* available, int count)
{
	if (available == nullptr || number < 0 || number >= count) return -1;
	return available[number] ? number : -1;
}

int ArmCalcCycle(int current, int direction, const bool* available, int count)
{
	if (available == nullptr || current < 0 || current >= count || (direction != 1 && direction != -1)) return -1;
	int next = current;
	for (int i = 0; i < count; ++i) {
		next += direction;
		if (next == count) next = 0;
		if (next < 0) next = count - 1;
		if (available[next]) return next;
	}
	return -1;
}

VEC3 ArmCalcShoulder(const VEC3& position, float yaw, int hand, float sideOffset, float height, float forwardOffset)
{
	const float side = (hand == 0 ? -1.0f : 1.0f) * sideOffset;
	const float c = cosf(yaw), s = sinf(yaw);
	return { position.X + c * side + s * forwardOffset, position.Y + height,
		position.Z - s * side + c * forwardOffset };
}

VEC3 ArmCalcRestDirection(float yaw, int hand, float pitch, float spread)
{
	const float angle = yaw + (hand == 0 ? -spread : spread);
	return ArmCalcPitchDirection({ sinf(angle), 0.0f, cosf(angle) }, pitch);
}

VEC3 ArmCalcPitchDirection(const VEC3& forward, float pitch)
{
	const VEC3 horizontal{ forward.X, 0.0f, forward.Z };
	const float length = Vec3Length(horizontal);
	const VEC3 direction = length > 0.00001f ? Vec3Scale(horizontal, 1.0f / length) : VEC3{ 0, 0, 1 };
	const float c = cosf(pitch);
	return { direction.X * c, sinf(pitch), direction.Z * c };
}

float ArmCalcAirRushPitch(bool offStage, bool freeLook, float cameraPitch, float offStagePitch)
{
	const float base = offStage ? offStagePitch : 0.0f;
	// 下へは突進しない。カメラが場外の角度より上を向いていれば、そちらを使う。
	return freeLook ? fmaxf(base, cameraPitch) : base;
}

float ArmCalcClipTime(int phase, float phaseTime, const float* phaseSeconds, const float* clipSeconds)
{
	float time = 0.0f;
	for (int i = 0; i < phase; ++i) time += clipSeconds[i];
	float ratio = phaseSeconds[phase] > 0.0f ? phaseTime / phaseSeconds[phase] : 1.0f;
	if (ratio < 0.0f) ratio = 0.0f;
	if (ratio > 1.0f) ratio = 1.0f;
	return time + clipSeconds[phase] * ratio;
}

VEC3 ArmCalcBlendDirection(const VEC3& a, const VEC3& b, float ratio)
{
	const float t = fmaxf(0.0f, fminf(1.0f, ratio));
	const VEC3 mixed = Vec3Add(Vec3Scale(a, 1.0f - t), Vec3Scale(b, t));
	const float length = Vec3Length(mixed);
	if (length > 0.00001f) return Vec3Scale(mixed, 1.0f / length);
	const float bLength = Vec3Length(b);
	return bLength > 0.00001f ? Vec3Scale(b, 1.0f / bLength) : VEC3{ 0, 0, 1 };
}

TENTACLE_PIECE_AXES ArmCalcRollAxes(const TENTACLE_PIECE_AXES& axes, float roll)
{
	if (roll == 0.0f) return axes;
	const float c = cosf(roll), s = sinf(roll);
	return { Vec3Add(Vec3Scale(axes.X, c), Vec3Scale(axes.Z, s)), axes.Y,
		Vec3Sub(Vec3Scale(axes.Z, c), Vec3Scale(axes.X, s)) };
}

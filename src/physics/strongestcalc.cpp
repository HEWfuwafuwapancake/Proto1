#include "physics/strongestcalc.h"
#include <cmath>

// 調整用の値
static constexpr float PICKUP_RADIUS = 0.9f; // 取れる球の半径（ふつうのカプセルより少し大きい）
static constexpr float PICKUP_CENTER_HEIGHT = 0.9f; // 取れる球の中心の、床からの高さ
static constexpr float SEARCH_STEP = 0.5f; // 中央に床がないとき、外へ探していく間隔（m）
static constexpr int SEARCH_ANGLES = 16; // 1周で調べる向きの数
static constexpr float PI = 3.14159265f;

bool StrongestCalcInFistPath(const STRONGEST_FIST_PATH& path, float reach, const CAPSULE& body)
{
	const VEC3 line = Vec3Sub(path.End, path.Start);
	const float length = Vec3Length(line);
	if (length <= 0.0f) return false;
	const VEC3 forward = Vec3Scale(line, 1.0f / length);
	// 進む向きに対する横（水平）と、線に垂直な上を作る。真上・真下へ進むときは X を横にする。
	VEC3 side{ forward.Z, 0.0f, -forward.X };
	const float sideLength = Vec3Length(side);
	side = sideLength > 0.0001f ? Vec3Scale(side, 1.0f / sideLength) : VEC3{ 1.0f, 0.0f, 0.0f };
	const VEC3 up{
		forward.Y * side.Z - forward.Z * side.Y,
		forward.Z * side.X - forward.X * side.Z,
		forward.X * side.Y - forward.Y * side.X,
	};
	const float tip = length * fminf(1.0f, fmaxf(0.0f, reach));
	const float margin = body.Radius;
	const VEC3 points[3] = { body.Start, Vec3Scale(Vec3Add(body.Start, body.End), 0.5f), body.End };
	for (const VEC3& point : points) {
		const VEC3 offset = Vec3Sub(point, path.Start);
		const float along = Vec3Dot(offset, forward);
		if (along < -margin || along > tip + margin) continue;
		if (fabsf(Vec3Dot(offset, side)) > path.HalfWidth + margin) continue;
		if (fabsf(Vec3Dot(offset, up)) > path.HalfHeight + margin) continue;
		return true;
	}
	return false;
}

VEC3 StrongestCalcFistEnd(const VEC3& feet, const VEC3& aim, float distance, float height)
{
	const VEC3 flat = StrongestCalcSteer(aim, {}, 0.0f);
	return { feet.X + flat.X * distance, feet.Y + height, feet.Z + flat.Z * distance };
}

bool StrongestCalcFindDiveLanding(const STAGE& stage, const VEC3& feet, float& landingY)
{
	return StageCalcFindLanding(stage, feet.X, feet.Z, feet.Y, stage.OutY, landingY)
		&& !StageCalcIsRingOut(stage, { feet.X, landingY, feet.Z });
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

bool StrongestCalcWaveReaches(const VEC3& center, float before, float after, const VEC3& feet, bool onGround)
{
	if (!onGround) return false;
	const float dx = feet.X - center.X;
	const float dz = feet.Z - center.Z;
	const float distance = sqrtf(dx * dx + dz * dz);
	return distance > before && distance <= after;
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
	m_Position = {};
	m_Active = false;
	m_Spawned = false;
}

bool StrongestCapsuleCalc::Step(const STAGE& stage, int remainingSeconds)
{
	if (m_Spawned || remainingSeconds > SPAWN_REMAINING_SECONDS) return false;
	m_Spawned = true;
	m_Active = true;
	m_Position = StrongestCalcSpawnPoint(stage);
	return true;
}

bool StrongestCapsuleCalc::IsTouching(const CAPSULE& body) const
{
	if (!m_Active) return false;
	VEC3 center = m_Position;
	center.Y += PICKUP_CENTER_HEIGHT;
	return CollisionSphereCapsule({ center, PICKUP_RADIUS }, body).Hit;
}

#include "physics/strongestcalc.h"
#include <cmath>

// 調整用の値
static constexpr float PICKUP_RADIUS = 0.9f; // 取れる球の半径（ふつうのカプセルより少し大きい）
static constexpr float PICKUP_CENTER_HEIGHT = 0.9f; // 取れる球の中心の、床からの高さ
static constexpr float SEARCH_STEP = 0.5f; // 中央に床がないとき、外へ探していく間隔（m）
static constexpr int SEARCH_ANGLES = 16; // 1周で調べる向きの数
static constexpr float PI = 3.14159265f;
static constexpr float TIME_EPSILON = 0.00001f; // 1/60 秒を足し続けたときの丸め誤差だけを吸収する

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

// 経過秒 seconds までに出た衝撃の数。
static int ShocksBy(float seconds, float interval, int count)
{
	if (interval <= 0.0f || seconds <= 0.0f) return 0;
	const int fired = static_cast<int>(floorf(seconds / interval + TIME_EPSILON));
	return fired < count ? fired : count;
}

int StrongestCalcCountShocks(float before, float after, float interval, int count)
{
	const int now = ShocksBy(after, interval, count);
	const int was = ShocksBy(before, interval, count);
	return now > was ? now - was : 0;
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

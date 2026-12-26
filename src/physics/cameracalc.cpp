#include <math.h>
#include "physics/cameracalc.h"
#include "core/mathutil.h"

//------------------------------------------------------------------------------
//	調整用の値
//------------------------------------------------------------------------------
// ロックオンの相手を囲むかぎ括弧の大きさ（高さ 720 の画面でのピクセル）
static constexpr float LOCK_FRAME_SCREEN_HEIGHT = 720.0f;	// 大きさの基準にする画面の高さ
static constexpr float LOCK_FRAME_PADDING = 1.15f;			// 体の上下の幅に対する、かぎ括弧の高さの倍率
static constexpr float LOCK_FRAME_MIN_HALF = 16.0f;			// かぎ括弧の高さの半分の最小（遠い相手）
static constexpr float LOCK_FRAME_MAX_HALF = 220.0f;		// かぎ括弧の高さの半分の最大（近い相手）


float CameraCalcAttackTurnYaw(float start, float goal, float maxAngle, float progress)
{
	const float t = fminf(1.0f, fmaxf(0.0f, progress));
	const float ease = t * t * (3.0f - 2.0f * t);
	const float delta = WrapYaw(goal - start);
	return WrapYaw(start + fmaxf(-maxAngle, fminf(maxAngle, delta)) * ease);
}

VEC3 CameraCalcOrbitPosition(const VEC3& target, float yaw, float pitch, float distance)
{
	const float dirX = cosf(pitch) * sinf(yaw);
	const float dirY = sinf(pitch);
	const float dirZ = cosf(pitch) * cosf(yaw);
	return { target.X - dirX * distance, target.Y - dirY * distance, target.Z - dirZ * distance };
}

// 地形のマップで、点が実体の区画の中（地盤の下面から上面の margin 上まで）にあるか調べる（片面の橋の下の点は、その下の区画で調べる）。
static bool InsideTerrain(const STAGE& stage, const VEC3& point, float margin)
{
	const int region = StageCalcFindFloor(stage, point.X, point.Y, point.Z);
	if (region < 0 || !stage.Regions[region].Solid) return false;
	const float top = StageCalcRegionHeight(stage.Regions[region], point.X, point.Z);
	return point.Y < top + margin && point.Y > stage.GroundBottomY - margin;
}

float CameraCalcClearDistance(const VEC3& target, float yaw, float pitch, float distance, const STAGE& stage, float margin, float nearRadius)
{
	if (distance <= 0.0f) return 0.0f;
	const VEC3 camera = CameraCalcOrbitPosition(target, yaw, pitch, distance);
	if (!stage.HasTerrain) return Vec3Length(Vec3Sub(CameraCalcClipToStage(target, camera, stage, margin), target));
	// 見ている点からカメラへ向かって進み、地形に入る手前で止める（頭のまわりは余白を付けない）。
	static constexpr int CLIP_SAMPLES = 32;
	if (InsideTerrain(stage, target, 0.0f)) return distance;
	const VEC3 delta = Vec3Sub(camera, target);
	for (int i = 1; i <= CLIP_SAMPLES; ++i) {
		const float t = (float)i / CLIP_SAMPLES;
		const VEC3 point = Vec3Add(target, Vec3Scale(delta, t));
		if (InsideTerrain(stage, point, t * distance <= nearRadius ? 0.0f : margin)) return distance * (float)(i - 1) / CLIP_SAMPLES;
	}
	return distance;
}

float CameraCalcClearPitch(const VEC3& target, float yaw, float pitch, float distance, float minPitch, float step,
	const STAGE& stage, float margin, float nearRadius)
{
	if (!stage.HasTerrain || step <= 0.0f) return pitch;
	minPitch = fminf(minPitch, pitch);
	float bestPitch = pitch;
	float bestDistance = -1.0f;
	for (float p = pitch; ; p -= step) {
		const float candidate = fmaxf(p, minPitch);
		const float clear = CameraCalcClearDistance(target, yaw, candidate, distance, stage, margin, nearRadius);
		if (clear >= distance) return candidate;
		if (clear > bestDistance) { bestDistance = clear; bestPitch = candidate; }
		if (candidate <= minPitch) break;
	}
	return bestPitch;
}

VEC3 CameraCalcClipToStage(const VEC3& target, const VEC3& camera, const STAGE& stage, float margin)
{
	if (stage.HasTerrain) {
		// 見ている点からカメラへ向かって進み、建物や地盤に入る手前で止める。
		static constexpr int CLIP_SAMPLES = 32;
		const VEC3 delta = Vec3Sub(camera, target);
		if (InsideTerrain(stage, target, 0.0f)) return camera;
		for (int i = 1; i <= CLIP_SAMPLES; ++i) {
			const VEC3 point = Vec3Add(target, Vec3Scale(delta, (float)i / CLIP_SAMPLES));
			if (InsideTerrain(stage, point, margin)) return Vec3Add(target, Vec3Scale(delta, (float)(i - 1) / CLIP_SAMPLES));
		}
		return camera;
	}
	// 浮島の箱（margin だけ大きくする）
	const float boxMin[3] = { stage.CenterX - stage.HalfWidth - margin, stage.TopY - stage.Thickness - margin, stage.CenterZ - stage.HalfDepth - margin };
	const float boxMax[3] = { stage.CenterX + stage.HalfWidth + margin, stage.TopY + margin, stage.CenterZ + stage.HalfDepth + margin };
	const float start[3] = { target.X, target.Y, target.Z };
	const float delta[3] = { camera.X - target.X, camera.Y - target.Y, camera.Z - target.Z };

	// 見ている点が箱の中なら、近づけようがない
	bool inside = true;
	for (int i = 0; i < 3; i++) {
		if (start[i] < boxMin[i] || start[i] > boxMax[i]) {
			inside = false;
		}
	}
	if (inside) {
		return camera;
	}

	// 線（start + delta × t、t は 0〜1）が箱に入る t を、軸ごとの「入る・出る」の範囲を重ねて求める（スラブ法）
	float enter = 0.0f;
	float exit = 1.0f;
	for (int i = 0; i < 3; i++) {
		if (fabsf(delta[i]) < 1.0e-6f) {
			// この軸には動かない：箱の範囲の外なら、ぶつからない
			if (start[i] < boxMin[i] || start[i] > boxMax[i]) {
				return camera;
			}
			continue;
		}
		float t0 = (boxMin[i] - start[i]) / delta[i];
		float t1 = (boxMax[i] - start[i]) / delta[i];
		if (t0 > t1) {
			const float swap = t0;
			t0 = t1;
			t1 = swap;
		}
		if (t0 > enter) enter = t0;
		if (t1 < exit) exit = t1;
		if (enter > exit) {
			return camera;	// どの軸の範囲も重ならない：ぶつからない
		}
	}

	// 箱に入るところ（enter）まで近づける
	return { start[0] + delta[0] * enter, start[1] + delta[1] * enter, start[2] + delta[2] * enter };
}

float CameraCalcSmoothDamp(float current, float target, float& velocity, float smoothTime, float dt)
{
	if (dt <= 0.0f) return current;
	// 臨界減衰バネ。速度を持ち越し、目標が変わっても今の動きから滑らかにつなぐ。
	const float omega = 2.0f / fmaxf(smoothTime, 0.0001f);
	const float x = omega * dt;
	const float decay = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
	const float change = current - target;
	const float step = (velocity + omega * change) * dt;
	velocity = (velocity - omega * step) * decay;
	const float result = target + (change + step) * decay;
	// 持ち越した速度で目標を越える場合は、目標で止める。
	if ((target > current && result > target) || (target < current && result < target)) {
		velocity = 0.0f;
		return target;
	}
	return result;
}

float CameraCalcSmoothDampAngle(float current, float target, float& velocity, float smoothTime, float dt)
{
	if (dt <= 0.0f) return current;
	const float nearest = current + WrapYaw(target - current);
	return WrapYaw(CameraCalcSmoothDamp(current, nearest, velocity, smoothTime, dt));
}

float CameraCalcYawTo(const VEC3& from, const VEC3& to, float fallbackYaw)
{
	const VEC3 delta = Vec3Sub(to, from);
	if (delta.X * delta.X + delta.Z * delta.Z < 1.0e-8f) return fallbackYaw;
	return atan2f(delta.X, delta.Z);
}

int CameraCalcPickFocus(float yaw, const VEC3& player, const CAMERA_FOCUS_TARGET* targets,
	int count, int current, float maxAngle, float maxDistance, float bonus)
{
	int best = -1;
	float bestScore = maxAngle + 1.0f;
	for (int i = 0; i < count; ++i) {
		const VEC3 delta = Vec3Sub(targets[i].Position, player);
		if (!targets[i].Available || Vec3LengthSq(delta) > maxDistance * maxDistance) continue;
		// 真上・真下の敵には水平の狙いが定まらない。
		if (delta.X * delta.X + delta.Z * delta.Z < 1.0e-8f) continue;
		const float angle = fabsf(WrapYaw(CameraCalcYawTo(player, targets[i].Position, yaw) - yaw));
		if (angle > maxAngle) continue;
		const float score = angle - (i == current ? bonus : 0.0f);
		if (score < bestScore) { bestScore = score; best = i; }
	}
	return best;
}

int CameraCalcNextTarget(const VEC3& player, const CAMERA_FOCUS_TARGET* targets,
	int count, int current, int direction)
{
	if (current < 0 || current >= count || !targets[current].Available) return -1;
	if (direction == 0) return current;
	const VEC3 origin = Vec3Sub(targets[current].Position, player);
	if (origin.X * origin.X + origin.Z * origin.Z < 1.0e-8f) return current;
	const float yaw = CameraCalcYawTo(player, targets[current].Position, 0.0f);
	int best = current;
	float bestAngle = 4.0f;
	for (int i = 0; i < count; ++i) {
		if (i == current || !targets[i].Available) continue;
		const VEC3 delta = Vec3Sub(targets[i].Position, player);
		if (delta.X * delta.X + delta.Z * delta.Z < 1.0e-8f) continue;
		const float angle = WrapYaw(CameraCalcYawTo(player, targets[i].Position, yaw) - yaw);
		const float sideAngle = direction > 0 ? angle : -angle;
		if (sideAngle > 0.0f && sideAngle < bestAngle) {
			best = i;
			bestAngle = sideAngle;
		}
	}
	return best;
}

int CameraCalcSideTarget(const VEC3& player, float yaw, const CAMERA_FOCUS_TARGET* targets,
	int count, int exclude, int direction)
{
	if (direction == 0) return -1;
	int best = -1;
	float bestAngle = 4.0f;
	for (int i = 0; i < count; ++i) {
		if (i == exclude || !targets[i].Available) continue;
		const VEC3 delta = Vec3Sub(targets[i].Position, player);
		if (delta.X * delta.X + delta.Z * delta.Z < 1.0e-8f) continue;
		// 基準の向きからの角度（右回りがプラス）。指定した側にいる敵だけを比べる。
		const float angle = WrapYaw(CameraCalcYawTo(player, targets[i].Position, yaw) - yaw);
		const float sideAngle = direction > 0 ? angle : -angle;
		if (sideAngle > 0.0f && sideAngle < bestAngle) {
			best = i;
			bestAngle = sideAngle;
		}
	}
	return best;
}

VEC3 CameraCalcFocusPoint(const VEC3& player, const VEC3& enemy, float yaw, float pitch,
	float distance, float fov, float aspect, float margin, float radius, float rate)
{
	const VEC3 delta = Vec3Sub(enemy, player);
	const VEC3 forward{ cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw) };
	const VEC3 right{ cosf(yaw), 0.0f, -sinf(yaw) };
	const VEC3 up{ -sinf(pitch) * sinf(yaw), cosf(pitch), -sinf(pitch) * cosf(yaw) };
	const float tanY = tanf(fov * 0.5f) * (1.0f - margin);
	const float limits[2]{ tanY * aspect, tanY };
	const float sides[2]{ fabsf(Vec3Dot(delta, right)), fabsf(Vec3Dot(delta, up)) };
	float shift = fmaxf(0.0f, fminf(1.0f, rate));
	for (int axis = 0; axis < 2; ++axis) {
		// 球全体が視錐台の内側に入る条件。敵側への奥行きのずれも考慮する。
		const float room = distance * limits[axis] - radius * sqrtf(1.0f + limits[axis] * limits[axis]);
		const float cost = sides[axis] + limits[axis] * Vec3Dot(delta, forward);
		if (room <= 0.0f) return player;
		if (cost > 0.0f) shift = fminf(shift, room / cost);
	}
	return Vec3Add(player, Vec3Scale(delta, shift));
}

float CameraCalcSideOffsetGoal(bool lockOn, float moveX, float shoulder, float drift)
{
	const float move = moveX > 1.0f ? 1.0f : (moveX < -1.0f ? -1.0f : moveX);
	// 右へ動くとカメラを左へ残すので、キャラは画面の右へ流れる。
	return (lockOn ? shoulder : 0.0f) - move * drift;
}

VEC3 CameraCalcSideShift(const VEC3& point, float yaw, float offset)
{
	// 正面 (sin yaw, 0, cos yaw) に対する右は (cos yaw, 0, -sin yaw)（左手系）。
	return { point.X + cosf(yaw) * offset, point.Y, point.Z - sinf(yaw) * offset };
}

// 点を画面へ写す（画面の半分の幅・高さを1とした位置）。カメラの後ろなら false。
static bool ProjectToScreen(const CAMERA_VIEW& view, const VEC3& point, float& x, float& y)
{
	// カメラの正面・右・上（左手系。右は正面と真上の外積）。
	const VEC3 forward{ cosf(view.Pitch) * sinf(view.Yaw), sinf(view.Pitch), cosf(view.Pitch) * cosf(view.Yaw) };
	const VEC3 right{ cosf(view.Yaw), 0.0f, -sinf(view.Yaw) };
	const VEC3 up{ -sinf(view.Pitch) * sinf(view.Yaw), cosf(view.Pitch), -sinf(view.Pitch) * cosf(view.Yaw) };
	const VEC3 offset = Vec3Sub(point, view.Eye);
	const float depth = Vec3Dot(offset, forward);
	if (depth <= 0.0f) return false;
	const float tanY = tanf(view.Fov * 0.5f);
	x = Vec3Dot(offset, right) / (depth * tanY * view.Aspect);
	y = Vec3Dot(offset, up) / (depth * tanY);
	return true;
}

float CameraCalcLockFrameHalfHeight(float bodyPixels)
{
	const float half = bodyPixels * 0.5f * LOCK_FRAME_PADDING;
	return fmaxf(LOCK_FRAME_MIN_HALF, fminf(LOCK_FRAME_MAX_HALF, half));
}

bool CameraCalcIsOnScreen(const CAMERA_VIEW& view, const VEC3& point)
{
	float x = 0.0f, y = 0.0f;
	return ProjectToScreen(view, point, x, y) && fabsf(x) <= 1.0f && fabsf(y) <= 1.0f;
}

bool CameraCalcLockFrameFits(const CAMERA_VIEW& view, const VEC3& center, float bodyHeight, float margin)
{
	if (!CameraCalcIsOnScreen(view, center)) return false;
	const VEC3 half{ 0.0f, bodyHeight * 0.5f, 0.0f };
	float topX = 0.0f, topY = 0.0f, bottomX = 0.0f, bottomY = 0.0f;
	if (!ProjectToScreen(view, Vec3Add(center, half), topX, topY) || !ProjectToScreen(view, Vec3Sub(center, half), bottomX, bottomY)) return false;
	const float halfScreen = LOCK_FRAME_SCREEN_HEIGHT * 0.5f;
	const float halfWidth = CameraCalcLockFrameHalfHeight(fabsf(topY - bottomY) * halfScreen) * CAMERA_LOCK_FRAME_ASPECT;
	return fabsf((topX + bottomX) * 0.5f) + halfWidth / (halfScreen * view.Aspect) <= 1.0f - margin;
}

bool CameraCalcIsInFront(float yaw, const VEC3& player, const VEC3& target)
{
	const VEC3 delta = Vec3Sub(target, player);
	return delta.X * sinf(yaw) + delta.Z * cosf(yaw) >= 0.0f;
}

int CameraCalcPickLock(const CAMERA_VIEW& view, const VEC3& player, const CAMERA_FOCUS_TARGET* targets,
	int count, int current, const CAMERA_LOCK_PARAMS& params)
{
	int best = -1;
	bool bestFront = false;
	float bestScore = 0.0f;
	for (int i = 0; i < count; ++i) {
		if (!targets[i].Available) continue;
		const VEC3& position = targets[i].Position;
		if (Vec3Length(Vec3Sub(position, view.Eye)) > params.MaxDistance) continue;
		if (!CameraCalcLockFrameFits(view, position, params.BodyHeight, i == current ? 0.0f : params.ScreenMargin)) continue;
		const bool front = CameraCalcIsInFront(view.Yaw, player, position);
		const float angle = fabsf(WrapYaw(CameraCalcYawTo(view.Eye, position, view.Yaw) - view.Yaw));
		const float score = angle + Vec3Length(Vec3Sub(position, player)) * params.DistanceWeight - (i == current ? params.KeepBonus : 0.0f);
		// 前の相手がいれば、後ろの相手は選ばない。
		if (best >= 0 && (front == bestFront ? score >= bestScore : !front)) continue;
		best = i;
		bestFront = front;
		bestScore = score;
	}
	return best;
}

int CameraCalcPickVisible(const VEC3& eye, float yaw, float pitch, float fov, float aspect, float margin,
	float maxDistance, const CAMERA_FOCUS_TARGET* targets, int count, int current, float bonus)
{
	// カメラの正面・右・上（左手系。右は正面と真上の外積）。
	const VEC3 forward{ cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw) };
	const VEC3 right{ cosf(yaw), 0.0f, -sinf(yaw) };
	const VEC3 up{ -sinf(pitch) * sinf(yaw), cosf(pitch), -sinf(pitch) * cosf(yaw) };
	const float tanY = tanf(fov * 0.5f);
	const float tanX = tanY * aspect;
	const float inside = 1.0f - margin;
	int best = -1;
	float bestScore = 0.0f;
	for (int i = 0; i < count; ++i) {
		if (!targets[i].Available) continue;
		const VEC3 offset = Vec3Sub(targets[i].Position, eye);
		const float depth = Vec3Dot(offset, forward);
		if (depth <= 0.0f || Vec3Length(offset) > maxDistance) continue;
		// 画面の半分の幅・高さを1とした位置。
		const float x = Vec3Dot(offset, right) / (depth * tanX);
		const float y = Vec3Dot(offset, up) / (depth * tanY);
		if (fabsf(x) > inside || fabsf(y) > inside) continue;
		float score = sqrtf(x * x + y * y);
		if (i == current) score -= bonus;
		if (best < 0 || score < bestScore) {
			best = i;
			bestScore = score;
		}
	}
	return best;
}

void CameraShakeCalc::Reset()
{
	m_Strength = 0.0f;
	m_Time = 0.0f;
}

void CameraShakeCalc::Add(float strength)
{
	if (strength <= 0.0f) return;
	if (m_Strength <= 0.0f) m_Time = 0.0f;
	m_Strength = fminf(1.0f, m_Strength + strength);
}

void CameraShakeCalc::Step(float dt, float decayPerSecond)
{
	if (m_Strength <= 0.0f || dt <= 0.0f) return;
	m_Time += dt;
	m_Strength = fmaxf(0.0f, m_Strength - decayPerSecond * dt);
}

VEC3 CameraCalcShakeOffset(float strength, float time, float amplitude)
{
	// 軸ごとに少し違う速さのサインを2本ずつ重ね、同じ形のくり返しに見えないようにする。
	const float scale = amplitude * strength;
	return {
		scale * (sinf(time * 61.0f) * 0.7f + sinf(time * 97.0f + 1.3f) * 0.3f),
		scale * (sinf(time * 73.0f + 0.7f) * 0.7f + sinf(time * 113.0f + 2.1f) * 0.3f),
		scale * (sinf(time * 67.0f + 2.5f) * 0.7f + sinf(time * 89.0f + 0.4f) * 0.3f),
	};
}

VEC3 CameraCalcSwayOffset(float rest, float total, float amplitude)
{
	if (rest <= 0.0f || total <= 0.0f) return {};
	// 横へ1往復する間に、上下は少し早く小さく動く。船の上のように、切り返しのゆるい波だけにする。
	const float angle = 6.2831853f * (1.0f - fminf(1.0f, rest / total));
	const float swell = amplitude * sinf(angle * 0.5f);
	return { swell * sinf(angle), swell * 0.5f * sinf(angle * 1.5f), 0.0f };
}

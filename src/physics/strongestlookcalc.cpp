#include "physics/strongestlookcalc.h"
#include <math.h>
#include <stddef.h>

// 調整用の値（Maya の見本 review/317 に合わせる）
static constexpr float HIDDEN = 1.33f; // 撃つ前と戻したあと、拳の中心を輪の奥へ隠しておく長さ（m）
static constexpr float OPEN_FRAME = 5.4f; // 輪が全開になるコマ
static constexpr float ARMOUR_START = 1.0f; // 拳がこれだけ出たら装甲が開き始める（m）
static constexpr float ARMOUR_LENGTH = 1.7f; // 装甲が開き終わるまでに、さらに出る長さ（m）
static constexpr float ARMOUR_SHUT_FRAME = 11.0f;
static constexpr float ARMOUR_OPEN_FRAME = 20.0f;
static constexpr float CHARGE_INTRO = 0.12f;
static constexpr float CHARGE_LOOP = 0.6f;
static constexpr float LEAP_RAISED_FRAME = 22.8f; // 両腕を振り上げて待つコマ
static constexpr float SWING_SECONDS = 0.12f; // 着地の何秒前から振り下ろすか
static constexpr float DISSOLVE_START = 0.22f; // 着地から、拳がほどけ始めるまでの秒
static constexpr float DISSOLVE_END = 1.10f;
static constexpr float SLAM_CLOSE_END = 1.40f; // 着地から、輪が閉じ終わるまでの秒
static constexpr float PORTAL_HOLD_FRAME = 24.0f; // 輪を開いたまま待つコマ

namespace {
struct POINT { float At, Value; };
}

static float Clamp01(float value) { return fminf(1.0f, fmaxf(0.0f, value)); }
static float Smooth(float rate) { return rate * rate * (3.0f - 2.0f * rate); }

// 並んだ点の間を直線でつなぐ。
template<size_t N>
static float Curve(const POINT (&points)[N], float at)
{
	if (at <= points[0].At) return points[0].Value;
	for (size_t i = 1; i < N; ++i) {
		if (at > points[i].At) continue;
		const POINT& a = points[i - 1];
		const POINT& b = points[i];
		return a.Value + (b.Value - a.Value) * (at - a.At) / (b.At - a.At);
	}
	return points[N - 1].Value;
}

float StrongestLookTapExtend(float frame, float length)
{
	if (frame < STRONGEST_TAP_FIRE_FRAME) return -HIDDEN * (1.0f - Clamp01((frame - OPEN_FRAME) / (STRONGEST_TAP_FIRE_FRAME - OPEN_FRAME)));
	if (frame <= STRONGEST_TAP_END_FRAME) return length * (frame - STRONGEST_TAP_FIRE_FRAME) / (STRONGEST_TAP_END_FRAME - STRONGEST_TAP_FIRE_FRAME);
	const float back = Smooth(Clamp01((frame - STRONGEST_TAP_END_FRAME) / (STRONGEST_TAP_CLOSE_FRAME - STRONGEST_TAP_END_FRAME)));
	return length + (-HIDDEN - length) * back;
}

float StrongestLookArmourFrame(float extend)
{
	return ARMOUR_SHUT_FRAME + (ARMOUR_OPEN_FRAME - ARMOUR_SHUT_FRAME) * Clamp01((extend - ARMOUR_START) / ARMOUR_LENGTH);
}

float StrongestLookHole(float extend)
{
	static constexpr POINT points[] = { { -10.0f, 0.0f }, { -6.0f, 12.0f }, { -2.0f, 14.7f }, { 8.0f, 14.7f }, { 13.0f, 12.8f }, { 33.0f, 12.8f }, { 39.0f, 8.2f } };
	return Curve(points, extend);
}

float StrongestLookChargeTime(float seconds)
{
	return seconds < CHARGE_INTRO ? seconds : CHARGE_INTRO + fmodf(seconds - CHARGE_INTRO, CHARGE_LOOP);
}

float StrongestLookSwing(float time, float landing)
{
	return landing < 0.0f ? 0.0f : Clamp01((time - (landing - SWING_SECONDS)) / SWING_SECONDS);
}

float StrongestLookLeapFrame(float time, float landing)
{
	const float swing = StrongestLookSwing(time, landing);
	// 跳ぶ時間が短いときは、振り上げの途中から振り下ろす。
	const float raised = landing < 0.0f ? time : fminf(time, landing - SWING_SECONDS);
	const float frame = fminf(LEAP_RAISED_FRAME, fmaxf(0.0f, raised) * 60.0f);
	return frame + (STRONGEST_SLAM_HIT_FRAME - frame) * swing;
}

float StrongestLookDissolve(float seconds)
{
	return Smooth(Clamp01((seconds - DISSOLVE_START) / (DISSOLVE_END - DISSOLVE_START)));
}

float StrongestLookSlamPortalFrame(bool landed, float seconds)
{
	if (!landed) return fminf(PORTAL_HOLD_FRAME, seconds * 60.0f);
	if (seconds < DISSOLVE_END) return PORTAL_HOLD_FRAME;
	return STRONGEST_TAP_CLOSE_FRAME + (STRONGEST_TAP_LAST_FRAME - STRONGEST_TAP_CLOSE_FRAME) * Clamp01((seconds - DISSOLVE_END) / (SLAM_CLOSE_END - DISSOLVE_END));
}

float StrongestLookRecoil(float seconds, float length)
{
	if (seconds < 0.0f || seconds >= length) return 0.0f;
	// 速く沈んで、ゆっくり戻る。
	const float rate = seconds / length;
	return rate < 0.35f ? Smooth(rate / 0.35f) : 1.0f - Smooth((rate - 0.35f) / 0.65f);
}

float StrongestLookHandGlow(float frame)
{
	static constexpr POINT points[] = { { 0.0f, 0.45f }, { 1.5f, 2.4f }, { 5.0f, 0.9f }, { 8.6f, 1.8f }, { 14.0f, 0.5f }, { 54.0f, 0.45f } };
	return Curve(points, frame);
}

float StrongestLookPortalGlow(float frame)
{
	static constexpr POINT points[] = { { 2.0f, 0.3f }, { 6.4f, 1.4f }, { 9.0f, 1.9f }, { 20.0f, 0.4f } };
	return Curve(points, frame);
}

float StrongestLookOmen(float frame)
{
	static constexpr POINT points[] = { { 5.4f, 0.0f }, { 6.6f, 0.8f }, { 8.4f, 0.9f }, { 9.0f, 0.0f } };
	return Curve(points, frame);
}

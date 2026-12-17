#include "physics/toycalc.h"
#include <math.h>

// 調整用の値。長さはワールド座標。遠くの場外でも×を見分けられるよう大きくする。
static constexpr float LIFE[TOY_COUNT] = { 0.6f, 1.2f, 1.0f, 1.5f };
static constexpr int COUNT[TOY_COUNT] = { 6, 13, 10, 7 };
static constexpr float HALF_TURN = 3.14159265f;
static constexpr float BREAK_GRAVITY = 7.5f;
static constexpr float FADE_START = 0.62f;

int ToyCalcCount(TOY_KIND kind) { return COUNT[kind]; }
float ToyCalcLife(TOY_KIND kind) { return LIFE[kind]; }

static float EaseOut(float t)
{
	const float left = fmaxf(0.0f, 1.0f - t);
	return 1.0f - left * left * left;
}

TOY_POSE ToyCalcPose(TOY_KIND kind, int piece, float seconds)
{
	const float t = seconds / LIFE[kind];
	if (t >= 1.0f) return {};
	const float alpha = fminf(1.0f, (1.0f - t) / (1.0f - FADE_START));
	const float pop = EaseOut(t * 7.0f) * alpha;
	const float spread = EaseOut(t * 1.6f);
	const float spin = (piece % 2 == 0 ? 1.0f : -1.0f) * t;
	const float scale = 0.68f + 0.16f * (piece % 3);
	const float angle = 2.0f * HALF_TURN * piece / COUNT[kind] + 0.28f;
	switch (kind) {
	case TOY_OUT: {
		if (piece == 0) return { 0, 0, (3.6f + 0.5f * sinf(t * 14.0f)) * pop, 0, alpha };
		const float a = 2.0f * HALF_TURN * (piece - 1) / (COUNT[kind] - 1) + 0.12f;
		const float r = (1.5f + 3.2f * spread) * scale;
		return { r * cosf(a), r * sinf(a), 0.94f * scale * pop, 0.31f * sinf(spin * 6.0f), alpha };
	}
	case TOY_SCORE: {
		if (piece == 0) return { 0, 0.36f * spread + 0.08f * sinf(t * 14.0f), 0.82f * pop, 0, alpha };
		const float a = HALF_TURN * (piece - 0.5f) / (COUNT[kind] - 1);
		return { 1.28f * cosf(a) * spread, 1.17f * sinf(a) * spread - 0.48f * t * t,
			0.39f * scale * pop, spin * 2.0f, alpha };
	}
	case TOY_BREAK: {
		const float r = 1.94f * spread * scale;
		return { r * cosf(angle), r * sinf(angle) + seconds * (1.6f - BREAK_GRAVITY * seconds * 0.5f),
			0.43f * scale * pop, angle + spin * 3.0f, alpha };
	}
	default: {
		const float r = 0.34f + 1.04f * spread * scale;
		return { r * cosf(angle), r * sinf(angle), 0.57f * scale * pop * (1.0f - 0.45f * t),
			angle + spin * 1.8f, alpha };
	}
	}
}

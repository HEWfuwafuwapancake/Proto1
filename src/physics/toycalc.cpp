#include "physics/toycalc.h"
#include <math.h>

// 調整用の値。長さはワールド座標。遠くの場外でも×を見分けられるよう大きくする。
static constexpr float LIFE[TOY_COUNT] = { 0.6f, 1.2f, 1.0f, 1.5f, 0.25f, 0.25f, 0.42f, 0.62f, 0.48f };
static constexpr int COUNT[TOY_COUNT] = { 6, 13, 10, 7, 10, 20, 8, 7, 7 };
static constexpr float HALF_TURN = 3.14159265f;
static constexpr float BREAK_GRAVITY = 7.5f;
static constexpr float FADE_START = 0.62f;
// 土ぼこりの□：透けさせずはっきり出し、短い寿命でぱっと消す。横の動き（DUST_DRIFT）は小さく、上の動き（DUST_RISE）を大きくする。
static constexpr float DUST_INNER = 0.15f; // 出る所の、真ん中から横へのいちばん近い距離
static constexpr float DUST_WIDTH = 0.55f; // 出る所の、横のばらつき
static constexpr float DUST_DRIFT = 0.15f; // 消えるまでに横へ動く距離
static constexpr float DUST_RISE = 1.7f; // 消えるまでに上へ動く距離（粒ごとに 1〜1.6 倍）
static constexpr float DUST_SIZE = 0.46f;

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
	case TOY_GIMMICK: {
		// 足元から左右へ。高さを交互に変えて＝の二本線を読みやすくする。
		constexpr float rise[] = { 0.86f, 0.52f, 0.72f, 0.32f };
		const int lane = piece / 2;
		const float side = piece % 2 == 0 ? 1.0f : -1.0f;
		return { side * (0.06f + (0.25f + 0.25f * lane) * spread),
			0.07f + (rise[lane] + side * 0.06f) * EaseOut(t) - 0.16f * t * t,
			0.32f * scale * pop, side * (0.08f + 0.09f * lane) * spread, alpha };
	}
	case TOY_CAPSULE: {
		if (piece == 0) return { 0, 0.28f * sinf(t * HALF_TURN), 1.22f * pop, 0, alpha };
		const float a = HALF_TURN * (piece - 1) / 3.0f + 0.2f;
		return { 1.04f * spread * cosf(a), 0.22f * spread + 0.78f * spread * sinf(a),
			0.35f * scale * pop, spin * 2.0f, alpha };
	}
	case TOY_PICKUP: {
		const float r = 0.88f * scale * EaseOut(t * 4.0f) * (1.0f - t * t);
		return { r * cosf(angle), r * sinf(angle) + 0.3f * sinf(t * HALF_TURN),
			0.36f * scale * pop, angle + spin * 2.0f, alpha };
	}
	case TOY_DUST: {
		const float side = piece % 2 == 0 ? 1.0f : -1.0f;
		const float lane = static_cast<float>(piece / 2) / (COUNT[kind] / 2 - 1); // 0：内側、1：外側
		return { side * (DUST_INNER + DUST_WIDTH * lane + DUST_DRIFT * spread),
			DUST_SIZE * 0.5f + DUST_RISE * (1.0f + 0.3f * (piece % 3)) * EaseOut(t),
			DUST_SIZE * scale, angle + spin * 2.0f, 1.0f };
	}
	case TOY_DUST_RING:
		// 横の位置は ToyCalcOffset の円周で決めるので、ここでは上への動きだけ。
		return { 0.0f, DUST_SIZE * 0.5f + DUST_RISE * (1.0f + 0.3f * (piece % 3)) * EaseOut(t), DUST_SIZE * scale, angle + spin * 2.0f, 1.0f };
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

VEC3 ToyCalcOffset(TOY_KIND kind, int piece)
{
	if (kind != TOY_DUST_RING) return {};
	const float angle = 2.0f * HALF_TURN * piece / COUNT[kind];
	return { cosf(angle) * TOY_DUST_RING_RADIUS, 0.0f, sinf(angle) * TOY_DUST_RING_RADIUS };
}

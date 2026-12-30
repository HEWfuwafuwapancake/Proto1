#include "physics/podiumcalc.h"
#include <algorithm>

// 調整用の値
static constexpr float SECOND = 60.0f; // 1秒のフレーム数
static constexpr int SHAKE_FRAMES = 20; // 揺れと光が消えるまで
static constexpr int POSE_FRAMES = 20; // 決めポーズを取り終わるまで
static constexpr int TEXT_FRAMES = 8; // 文字が叩きつけられるまで
static constexpr int LIST_FRAMES = 20; // 勝者が右へ寄るまで
static constexpr int ROW_FRAMES = 14; // 順位の1行が入るまで
static constexpr float LIST_SCREEN = 0.27f; // 一覧のときの、勝者の画面での左右の位置
static constexpr float TIE_LIST_LEFT = -0.12f; // 一覧のときの、引き分けの人を並べる左端

// start から length フレームかけて 0 から 1 へ進む割合。
static float Rate(int frame, int start, int length)
{
	return std::min(1.0f, std::max(0.0f, (frame - start) / static_cast<float>(length)));
}

// 速く入って、ゆっくり止まる。
static float EaseOut(float t)
{
	return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

// start で強く出て、length フレームで消える。
static float Hit(int frame, int start, int length)
{
	if (frame < start) return 0.0f;
	const float rest = 1.0f - Rate(frame, start, length);
	return rest * rest;
}

PodiumCalc::PodiumCalc(const VersusCalc& versus, int frame)
{
	for (int i = 0; i < versus.GetHumanCount(); ++i) {
		const int slot = versus.GetRankedSlot(i);
		const int rank = versus.GetRank(slot);
		if (rank == 1) Winners[WinnerCount++] = { slot, rank, 0.0f };
		else Losers[LoserCount++] = { slot, rank, 0.0f };
	}

	// 引き分けは寄りのカットを挟まず、全員の全身を同時に見せる。
	const bool single = WinnerCount == 1;
	if (frame >= POSE_FRAME) {
		Cut = PODIUM_CUT_POSE;
		CutTime = Rate(frame, POSE_FRAME, LIST_FRAME - POSE_FRAME);
	}
	else if (single && frame >= FACE_FRAME) {
		Cut = PODIUM_CUT_FACE;
		CutTime = Rate(frame, FACE_FRAME, POSE_FRAME - FACE_FRAME);
	}
	else if (single && frame >= ARM_FRAME) {
		Cut = PODIUM_CUT_ARM;
		CutTime = Rate(frame, ARM_FRAME, FACE_FRAME - ARM_FRAME);
	}
	else CutTime = Rate(frame, 0, single ? ARM_FRAME : POSE_FRAME);

	const float fall = Rate(frame, FALL_FRAME, LAND_FRAME - FALL_FRAME);
	Fall = 1.0f - fall * fall;
	SinceLand = (frame - LAND_FRAME) / SECOND;
	Shake = std::max(Hit(frame, LAND_FRAME, SHAKE_FRAMES), Hit(frame, TEXT_FRAME, SHAKE_FRAMES));
	Flash = std::max(Shake, 0.6f * Hit(frame, POSE_FRAME, SHAKE_FRAMES / 2));
	Pose = Rate(frame, POSE_FRAME, POSE_FRAMES);
	Text = Rate(frame, TEXT_FRAME - TEXT_FRAMES, TEXT_FRAMES);
	List = EaseOut(Rate(frame, LIST_FRAME, LIST_FRAMES));
	Overlay = EaseOut(Rate(frame, FRAMES, SLIDE_FRAMES));

	// 1人は真ん中から右へ寄せる。引き分けは画面を等分し、一覧では右側に詰めて並べる。
	for (int i = 0; i < WinnerCount; ++i) {
		const float part = (i + 0.5f) / WinnerCount;
		const float wide = part * 2.0f - 1.0f;
		const float list = single ? LIST_SCREEN : TIE_LIST_LEFT + part * (1.0f - TIE_LIST_LEFT);
		Winners[i].Screen = wide + (list - wide) * List;
	}
}

float PodiumCalc::CalcRow(int frame, int order)
{
	return EaseOut(Rate(frame, LIST_FRAME + order * ROW_GAP, ROW_FRAMES));
}

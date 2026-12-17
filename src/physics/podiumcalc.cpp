#include "physics/podiumcalc.h"
#include <algorithm>

static constexpr int INTRO = 36;
static constexpr int MOVE = 54;
static constexpr float GAP = 3.7f;
static constexpr float HEIGHTS[] = { 1.28f, 0.92f, 0.66f };

PodiumCalc::PodiumCalc(const VersusCalc& versus, int frame)
{
	int winners = 0;
	for (int i = 0; i < versus.GetHumanCount(); ++i) {
		const int slot = versus.GetRankedSlot(i);
		const int rank = versus.GetRank(slot);
		if (rank > 3) break;
		if (rank == 1) ++winners;
		Places[Count++] = { slot, rank, 0, HEIGHTS[rank - 1] };
	}
	// 1位の組を中央へ。同順位の中では参加枠順を保つ。
	const int left = (Count - winners) / 2;
	std::rotate(Places, Places + winners, Places + winners + left);
	for (int i = 0; i < Count; ++i) Places[i].X = (i - (Count - 1) * 0.5f) * GAP;

	Progress = std::min(1.0f, std::max(0.0f, (frame - INTRO) / static_cast<float>(MOVE)));
	const float ease = Progress * Progress * (3.0f - 2.0f * Progress);
	// 腕を掲げる瞬間だけ寄ってから少し引き、結果の表示に合わせて余白を作る。
	const float phase = (Progress - 0.52f) * 4.6f;
	const float pulse = std::max(0.0f, 1.0f - phase * phase);
	Impact = pulse * pulse;
	const float slide = std::min(1.0f, std::max(0.0f, (frame - FRAMES) / static_cast<float>(SLIDE_FRAMES)));
	Overlay = slide * (2.0f - slide);
	Angle = -0.48f * (1.0f - ease);
	Distance = std::max(6.6f, Count * 2.96f) + 1.3f * (1.0f - ease) - 0.46f * Impact + 1.0f * Overlay;
}

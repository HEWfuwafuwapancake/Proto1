#include "game/menuse.h"
#include "audio/se.h"
#include "physics/podiumcalc.h"

namespace
{
	// 立っているビットの数。
	int CountBits(unsigned bits)
	{
		int count = 0;
		for (; bits != 0; bits &= bits - 1) ++count;
		return count;
	}

	// 値を左右に変える画面か（端まで来た音を鳴らす画面）。
	bool IsValueScene(SCENE scene)
	{
		return scene == SCENE_OPTIONS || scene == SCENE_SOUND || scene == SCENE_ARM_COSTS;
	}
}

void MenuSe::Update(const MENU_SE_STATE& before, const MENU_SE_STATE& after, bool back, bool decide, bool side, bool tuningReset, bool optionsSaved)
{
	// オンライン：つながった・入ってきた・切れた・つながらなかった（画面に関係なく鳴らす）。
	if (after.Online) {
		if (after.NetError && !before.NetError) SePlay(SE_ONLINE_FAILED);
		if ((after.NetLost & ~before.NetLost) != 0) SePlay(SE_ONLINE_LOST);
		if (before.Online && CountBits(after.NetMask) > CountBits(before.NetMask)) {
			// 参加した側は、ホストとつながった瞬間（自分だけ → 2人以上）が「つながった」。それ以外は人が入ってきた。
			SePlay(!after.Host && CountBits(before.NetMask) <= 1 ? SE_ONLINE_CONNECTED : SE_ONLINE_JOINED);
		}
	}
	if (before.Scene != after.Scene) {
		// 結果画面に移ったら、幕が開く音（時間切れで移るのでボタンは見ない。優勝のメロディは勝利の曲が受け持つ）。
		if (after.Scene == SCENE_RESULT) {
			SePlay(SE_RESULT_CURTAIN, 0.45f);
			return;
		}
		// 試合が時間切れで結果へ移るときなど、ボタンを押していない切り替えでは鳴らさない。
		// 前の画面へ戻ったら、戻るボタンでも「戻る」の項目の決定でも戻るの音。
		// 試合中のメニューを開く・閉じるは専用の音（OPTIONS / R は決定のボタンではないので、画面で見る）。
		if (before.Scene == SCENE_RESULT && after.Scene == SCENE_MATCH) SePlay(SE_MENU_REMATCH);
		else if (before.Scene == SCENE_OPTIONS && SceneCalc::IsBackTransition(before.Scene, after.Scene)) SePlay(SE_MENU_OPTIONS_CLOSE);
		else if (back || (decide && SceneCalc::IsBackTransition(before.Scene, after.Scene))) SePlay(SE_MENU_BACK);
		else if (after.Scene == SCENE_PAUSE) SePlay(SE_MENU_PAUSE_OPEN);
		else if (before.Scene == SCENE_PAUSE && after.Scene == SCENE_MATCH) SePlay(SE_MENU_PAUSE_CLOSE);
		else if (before.Scene == SCENE_PAUSE) SePlay(SE_MENU_DECIDE);
		else if (before.Scene == SCENE_GAME_START && decide) SePlay(SE_MENU_GAME_START);
		else if (before.Scene == SCENE_MAP_SELECT && after.Scene == SCENE_MATCH) SePlay(SE_MENU_MAP_DECIDED);
		else if (after.Scene == SCENE_OPTIONS) SePlay(SE_MENU_OPTIONS_OPEN);
		else if (decide) SePlay(SE_MENU_PAGE);
		return;
	}
	if (after.Scene == SCENE_MATCH) return;
	// 勝者の登場：着地・決めポーズ・文字の衝撃・順位の行に音を合わせる（スキップで飛ばした分は鳴らさない）。
	if (after.Scene == SCENE_RESULT && after.Podium == before.Podium + 1 && after.Podium < PodiumCalc::FRAMES) {
		if (after.Podium == PodiumCalc::LAND_FRAME) {
			SePlay(SE_RESULT_LAND);
			SePlay(SE_HIT_WALL, 0.7f);
		}
		else if (after.Podium == PodiumCalc::POSE_FRAME) SePlay(SE_RESULT_POSE, 0.7f);
		else if (after.Podium == PodiumCalc::TEXT_FRAME) {
			SePlay(SE_HIT_FINISH, 0.8f);
			SePlay(SE_RESULT_POPPER, 0.7f);
		}
		const int row = after.Podium - PodiumCalc::LIST_FRAME;
		if (row >= 0 && row % PodiumCalc::ROW_GAP == 0 && row / PodiumCalc::ROW_GAP < CountBits(after.Joined)) SePlay(SE_RESULT_RANK, 0.6f);
		return;
	}
	// 「保存」：ファイルに書けたら保存の音。
	if (optionsSaved) {
		SePlay(SE_MENU_SAVED);
		return;
	}
	// 「標準に戻す」：変わった設定があれば変更の音、もう全部はじめの値なら戻るの音（どちらも1回だけ）。
	if (tuningReset) {
		SePlay(before.Values != after.Values ? SE_MENU_RESET : SE_MENU_BACK);
		return;
	}
	// キャラ選択：準備OK（全員がそろったら専用の音）・参加、取り消し・参加をやめるのは戻る。
	if ((after.Ready & ~before.Ready) != 0) {
		SePlay(after.Joined != 0 && after.Ready == after.Joined ? SE_MENU_ALL_READY : SE_MENU_READY);
		return;
	}
	if ((before.Ready & ~after.Ready) != 0 || (before.Joined & ~after.Joined) != 0) {
		SePlay((before.Joined & ~after.Joined) ? SE_MENU_LEAVE : SE_MENU_UNREADY);
		return;
	}
	if ((after.Joined & ~before.Joined) != 0) {
		static constexpr SE_ID join[] = { SE_MENU_JOIN1, SE_MENU_JOIN2, SE_MENU_JOIN3, SE_MENU_JOIN4 };
		for (int i = 0; i < FIGHTER_COUNT; ++i) {
			if ((after.Joined & ~before.Joined) & (1u << i)) SePlay(join[i]);
		}
		return;
	}
	// サウンドの画面で音量を変えたら、そのジャンルの音で大きさを聞かせる。
	if (after.Scene == SCENE_SOUND && before.Values != after.Values && before.Cursor == after.Cursor) {
		SePlaySlider(after.Cursor == SOUND_ITEM_BATTLE ? SE_VOLUME_BATTLE :
			after.Cursor == SOUND_ITEM_MENU ? SE_VOLUME_MENU :
			after.Cursor == SOUND_ITEM_BGM ? SE_VOLUME_BGM : SE_VOLUME_MASTER);
		return;
	}
	// IP の入力：1文字入れた・消した。
	if (after.Address.size() > before.Address.size()) {
		SePlay(SE_MENU_IP_TYPE);
		return;
	}
	if (after.Address.size() < before.Address.size()) {
		SePlay(SE_MENU_IP_DELETE);
		return;
	}
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const bool wasCpu = before.CpuLevels[i] != VERSUS_CPU_NONE;
		const bool cpu = after.CpuLevels[i] != VERSUS_CPU_NONE;
		if (cpu != wasCpu) {
			SePlay(cpu ? SE_MENU_CPU_ADD : SE_MENU_CPU_REMOVE);
			return;
		}
	}
	// キャラ・マップを切り替えた。
	if (before.Characters != after.Characters) {
		SePlay(SE_MENU_STARTUP, 0.64f);
		return;
	}
	if (before.Map != after.Map) {
		SePlay(SE_MENU_MAP);
		return;
	}
	// カーソル・選んでいる値が動いた。
	if (before.Cursor != after.Cursor || before.Rule != after.Rule || before.Focus != after.Focus
		|| before.Values != after.Values || before.CpuLevels != after.CpuLevels || before.Address != after.Address) {
		SePlay(SE_MENU_CURSOR);
		return;
	}
	// 値を変える画面で左右を押したのに何も変わらなかった（端まで来た）。
	if (side && IsValueScene(after.Scene)) SePlay(SE_MENU_EDGE);
}

#pragma once

#include "physics/vec3.h"

/// @brief 対戦に使う体の数（人とダミーを合わせて4体）
static constexpr int FIGHTER_COUNT = 4;
/// @brief 入力を持たないダミーの機器番号
static constexpr int VERSUS_DEVICE_DUMMY = -1;
/// @brief 段階Bの1人用入力（パッド0とキーボードを合成する）
static constexpr int VERSUS_DEVICE_COMBINED = -2;
/// @brief 別のPCで操作する人の機器番号（このPCのパッドへ出力しない）
static constexpr int VERSUS_DEVICE_REMOTE = -3;
/// @brief CPU が操作する体の機器番号（入力は CpuCalc が作る。オフラインだけ）
static constexpr int VERSUS_DEVICE_CPU = -4;

/// @brief 人のいない枠の相手（ダミーか CPU の強さ）
enum VERSUS_CPU_LEVEL
{
	VERSUS_CPU_NONE, ///< ダミー（その場に立つだけ）
	VERSUS_CPU_EASY, ///< CPU よわい
	VERSUS_CPU_NORMAL, ///< CPU ふつう
	VERSUS_CPU_HARD, ///< CPU つよい
	VERSUS_CPU_LEVEL_COUNT, ///< 種類の数（選ぶ値ではない）
};

/// @brief 体当たりの重なりを解く（人対ダミーは従来どおり、人対人は横の押し出しを半分ずつ受ける）
/// @param firstHuman 1体目の種類を設定する（true：人、false：ダミー）
/// @param secondHuman 2体目の種類を設定する（true：人、false：ダミー）
/// @return 重なりを解いたらtrue（ダミーどうしは動かさない）
bool VersusCalcPushBodies(VEC3& first, VEC3& second, bool firstHuman, bool secondHuman, float radius, float height);

/// @brief キャラ選択の画面で決定を押した結果
enum VERSUS_LOBBY_DECIDE
{
	VERSUS_LOBBY_DECIDE_NONE, ///< 何も起きない（満員・無効な機器・1P 以外が全員の準備OKのあとに押した）
	VERSUS_LOBBY_DECIDE_READY, ///< 準備OKにした
	VERSUS_LOBBY_DECIDE_START, ///< 全員が準備OKで、1P が押したので試合を始める
};

/// @brief キャラ選択の画面で戻るを押した結果
enum VERSUS_LOBBY_CANCEL
{
	VERSUS_LOBBY_CANCEL_NONE, ///< 何も起きない（参加していない機器）
	VERSUS_LOBBY_CANCEL_UNREADY, ///< 準備OKを取り消した
	VERSUS_LOBBY_CANCEL_LEAVE, ///< 参加をやめた（2P〜4P だけ）
	VERSUS_LOBBY_CANCEL_BACK, ///< 準備OKでない 1P が押したので、前の画面へ戻る
};

/// @brief キャラ選択で 1P がルールの行を選んでいるときの、選択位置の値（0〜3 はそのスロットのカード）
static constexpr int VERSUS_LOBBY_FOCUS_RULE = -1;

/// @brief 個人表彰の種類（距離は表示と同じ0.1m単位で同点を判定）
enum MATCH_AWARD
{
	AWARD_KO, ///< たおした数
	AWARD_DISTANCE, ///< 1回で飛ばした最長距離
	AWARD_PICKUP, ///< 拾ったカプセル数
	AWARD_COUNT ///< 賞の種類数
};

/// @brief スロットへの機器の割り当てと、最後の攻撃者・KO得点を計算する（DirectXなし）
class VersusCalc
{
public:
	/// @brief 全スロットをダミーにし、準備OK・攻撃者・得点を消す
	void Reset();
	/// @brief 参加者を保ったまま攻撃記録とKO数を消す（RETRY用）
	void ResetMatch();
	/// @brief キャラ選択の画面で決定を押す（準備OK → 全員が準備OKなら 1P で開始）
	/// @param device 決定を押した機器（パッド0〜3、キーボード4）
	VERSUS_LOBBY_DECIDE LobbyDecide(int device);
	/// @brief キャラ選択の画面で戻るを押す（準備OKの取り消し → 参加をやめる。1P は前の画面へ戻る）
	/// @param device 戻るを押した機器（パッド0〜3、キーボード4）
	VERSUS_LOBBY_CANCEL LobbyCancel(int device);
	/// @brief 全員の準備OKを消す（試合のあとにキャラ選択へ戻るとき）
	void ClearReady();
	/// @brief スロットの人が準備OKか取得する（ダミー・範囲外は false）
	bool IsReady(int slot) const;
	/// @brief 人が1人以上いて、全員が準備OKか取得する
	bool IsAllReady() const;
	/// @brief 機器が入っているスロットを取得する（入っていなければ -1）
	int FindSlot(int device) const;
	/// @brief 1P の左スティックの弾きで、キャラ選択の選択位置を動かす（上でルールの行、下でカードへ戻る、左右で横に並んだカードを 1P → 人のいない枠 の順に。両端で止まる）
	/// @param moveX 左右の入力（右がプラス）
	/// @param moveY 上下の入力（上がプラス。大きいほうの向きだけを使い、弾いて一度戻すたびに1つ動く）
	/// @param editSlots 人のいない枠を選べるかを設定する（true：選べる、false：ルールと 1P だけ。オンライン）
	void MoveLobbyFocus(float moveX, float moveY, bool editSlots);
	/// @brief 1P の選択位置を取得する（VERSUS_LOBBY_FOCUS_RULE、または 0〜3 のスロット）
	int GetLobbyFocus() const { return m_Focus; }
	/// @brief 人のいない枠の相手を ダミー ⇔ CPU よわい ⇔ ふつう ⇔ つよい の順に切り替える（端は反対の端へ回る。人のいる枠・範囲外は無視）
	/// @param slot 切り替えるスロット（0〜3）
	/// @param direction 切り替える向き（+1：強いほうへ、-1：弱いほうへ）
	void CycleCpu(int slot, int direction = 1);
	/// @brief 人のいない枠の相手の強さを取得する（ダミー・人のいる枠・範囲外は VERSUS_CPU_NONE）
	int GetCpuLevel(int slot) const;
	/// @brief 人のいない枠の相手が CPU か取得する（true：CPU、false：ダミー）
	bool IsCpu(int slot) const { return GetCpuLevel(slot) != VERSUS_CPU_NONE; }
	/// @brief 参加している人の数を取得する
	int GetHumanCount() const;
	/// @brief 機器を空いている先頭のスロットに割り当てる（同じ機器は既存スロット、満員・無効な機器は-1）
	/// @param device パッド0〜3、キーボード4、または1人用合成入力
	int AssignDevice(int device);
	/// @brief 指定スロットへオンラインの機器か CPU を設定する（remote・CPU は複数枠で使える。無効な指定は無視）
	void SetSlotDevice(int slot, int device);
	/// @brief スロットの機器番号を取得する（ダミー・範囲外は-1）
	int GetDevice(int slot) const;
	/// @brief 人が入っているスロットか取得する
	bool IsHuman(int slot) const;
	/// @brief 自分以外の有効なスロットを相手の候補にできるか取得する
	bool IsOpponent(int self, int target) const;
	/// @brief 命中した攻撃者を記録する（自分への攻撃は記録しない。ダミーも記録し、前の攻撃者を上書きする）
	void RecordAttack(int attacker, int target);
	/// @brief 場外になった体の最後の攻撃者が人なら+1し、その体の攻撃記録を消す
	void RecordOut(int target);
	/// @brief 通常・最強を問わず取得成功1回を数える
	void RecordPickup(int slot);
	/// @brief 飛ばした相手と吹っ飛び開始時の足元を記録する
	void BeginFlight(int attacker, int target, const VEC3& feet);
	/// @brief 開始点からの直線距離で記録を更新する（flying が true：継続、false：今回で終了）
	void TrackFlight(int target, const VEC3& feet, bool flying);
	/// @brief 受賞者の記録を返す（同点は全員、受賞なしは0）
	int GetAward(MATCH_AWARD award, int slot) const;
	/// @brief スロットのKO数を取得する（範囲外は0）
	int GetScore(int slot) const;
	/// @brief 人のKO順位を取得する（1から。同点は同順位。ダミー・範囲外は0）
	int GetRank(int slot) const;
	/// @brief KO数の多い順で並べた人のスロットを取得する（同点はスロット順、範囲外は-1）
	/// @param index 結果の表示順（0〜参加人数-1）
	int GetRankedSlot(int index) const;
	/// @brief 最後に攻撃したスロットを取得する（記録なし・範囲外は-1）
	int GetLastAttacker(int slot) const;

private:
	int m_Devices[FIGHTER_COUNT] = { -1, -1, -1, -1 };
	bool m_Ready[FIGHTER_COUNT] = {}; // キャラ選択の画面で準備OKにしたか
	int m_CpuLevels[FIGHTER_COUNT] = { VERSUS_CPU_NORMAL, VERSUS_CPU_NORMAL, VERSUS_CPU_NORMAL, VERSUS_CPU_NORMAL }; // 人のいない枠の相手（はじめは CPU ふつう）
	int m_Focus = 0; // 1P の選択位置（VERSUS_LOBBY_FOCUS_RULE か 0〜3）
	int m_CardFocus = 0; // ルールの行へ上がる前に選んでいたカード（下で戻る先）
	bool m_FocusReady = true; // スティックを一度戻したか（倒しっぱなしで動き続けない）
	int m_LastAttackers[FIGHTER_COUNT] = { -1, -1, -1, -1 };
	int m_Scores[FIGHTER_COUNT] = {};
	int m_Pickups[FIGHTER_COUNT] = {};
	int m_Distance[FIGHTER_COUNT] = {};
	int m_Launcher[FIGHTER_COUNT] = { -1, -1, -1, -1 };
	VEC3 m_LaunchFeet[FIGHTER_COUNT] = {};
};

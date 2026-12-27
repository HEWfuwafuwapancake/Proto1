#pragma once

#include "audio/se.h"
#include "game/fightermanager.h"
#include "physics/capsulecalc.h"
#include "physics/cameracalc.h"
#include "physics/matchcalc.h"
#include "physics/statuscalc.h"

class ArmCapsule;
class Camera;
class Match;
class Stage;
class StrongestCapsule;
class ArmManager;

/// @brief 試合中の状態の変わり方から、効果音を鳴らす（3・2・1・GO!・残り時間・得点・ロックオン・状態異常・足音など）
/// @details Game が毎フレームの最後に呼ぶ。前のフレームの状態を覚えておき、変わったことだけを見て鳴らす。
///          ゲームの計算には手を入れない（鳴らすだけ）。腕の当たり・被弾・場外などは、それぞれ起きた所で鳴らす
class BattleSe
{
public:
	/// @brief 試合を始めた・やり直したときに呼ぶ（次の Update で覚えている状態を今の状態にそろえ、開始のカウントダウンの合図に合わせて 3・2・1・GO! を鳴らす）
	void Reset();

	/// @brief 1フレーム分の変わり方を見て、効果音を鳴らす
	/// @param inMatch 試合の画面か（true：試合中、false：メニュー・結果など。試合の外では覚えている状態を消す）
	/// @param fighters 全員の体
	/// @param cameras スロットごとのカメラ（人のスロットだけ使う）
	/// @param match 試合の時間と状態
	/// @param capsules 腕カプセル
	/// @param stage ステージ（高台の通り抜けに使う）
	void Update(bool inMatch, const FighterManager& fighters, const Camera* cameras, const Match& match,
		const ArmCapsule& capsules, const Stage& stage, const StrongestCapsule& strongest, const ArmManager* arms);

private:
	// 1人分の前のフレームの状態
	struct SLOT_STATE
	{
		bool Active = false;
		int LockTarget = -1;         // 最後に音で知らせたロックの相手
		int LockPending = -1;        // 替わったばかりで、まだ音を鳴らしていない相手
		float LockPendingSeconds = 0.0f; // LockPending のまま続いている秒数
		bool Stun = false;
		bool Slow = false;
		bool Thorn = false;
		bool Hidden = false;
		bool Burn = false;
		bool Held = false;
		bool Running = false;
		float LastX = 0.0f;
		float LastZ = 0.0f;
		bool Plunging = false;
		float Percent = 0.0f;
		int Score = 0;
		int Streak = 0;
		VEC3 Feet{};
		float StepDistance = 0.0f; // 前の足音から地上を進んだ距離
	};

	void UpdateSlot(int slot, const FighterManager& fighters, const Camera& camera, const Stage& stage);
	void PlayForListener(int slot, SE_ID id) const; // その人がこの PC で遊ぶ人のときだけ、真ん中で鳴らす

	SLOT_STATE m_Slots[FIGHTER_COUNT];
	unsigned m_Leaders = 0;
	SeVoice m_Ambient;
	SeVoice m_Clock;
	SeVoice m_Accent;
	SeVoice m_Strong;
	SeVoice m_Aura;
	SeVoice m_Falling[FIGHTER_COUNT];
	SeVoice m_Strain[FIGHTER_COUNT];
	SeVoice m_StunSe[FIGHTER_COUNT];
	SeVoice m_BurnSe[FIGHTER_COUNT]; // 燃えている間の音（くり返す）
	bool m_CapsuleActive[ArmCapsuleCalc::CAPACITY] = {};
	bool m_SongStarted = false; // この試合の曲を流し始めたか
	bool m_Started = false; // 試合を始めてから、環境音を鳴らして今の状態を覚えたか
	MATCH_SIGN m_Sign = MATCH_SIGN_NONE; // 前のフレームの、開始のカウントダウンの合図（変わった瞬間に音を鳴らす）
	int m_Remaining = -1; // 前のフレームの残り秒数（表示の秒）
	bool m_Finished = false; // 前のフレームで時間切れだったか
};

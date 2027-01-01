#pragma once

#include "physics/matchcalc.h"
#include "physics/scenecalc.h"

class FighterManager;
class ArmManager;

/// @file match.h
/// @brief 試合の流れ（GAME は180秒、DEBUG は90秒。最後に攻撃して場外へ落とすと+1）
/// @details 始めは「3・2・1・はじめ！」のカウントダウンで、「はじめ！」まではプレイヤー・ダミー・触腕・制限時間が止まる（カメラは回せる）。
///          時間切れのあとは、プレイヤー・ダミー・触腕が止まる（カメラは回せる）。
///          OPTIONS / R で、いつでも最初からやり直せる。制限時間は match.cpp の「調整用の値」、計算は physics/matchcalc.h

/// @brief 試合の時間・得点・時間切れを管理する
class Match
{
public:

	/// @brief 試合を始める（全員の体の初期化のあとに呼ぶ）
	/// @param arms スロットごとの腕（FIGHTER_COUNT 個の配列。時間切れで人のスロットの腕を離す）
	void Initialize(const FighterManager& fighters, ArmManager* arms);

	/// @brief 次の Reset で使う試合のルールを設定する
	void SetRule(GAME_RULE rule) { m_Rule = rule; }

	/// @brief 状態を最初に戻し、開始のカウントダウンから始める（参照はそのまま）
	/// @param demo 展示試合の時間を使うか（true：75秒、false：通常の制限時間）
	void Reset(bool demo = false);

	/// @brief 開始のカウントダウンを飛ばして、すぐに試合中にする（腕の撮影用）
	void SkipCountdown(void);
	/// @brief 操作練習を60秒で開始する
	void StartTutorial();

	/// @brief 試合の終了処理（今は何もしない）
	void Finalize(void);

	/// @brief 全員のKO数の増分を取り込み、時間を進める
	/// @details 毎フレーム、FighterManager::Update のあと（ArmManager::Update のあと）に呼ぶ。やり直しは Game が受け持つ
	void Update(void);

	/// @brief 試合中か取得する（開始のカウントダウン中と時間切れのあとは、プレイヤー・ダミー・触腕を動かさないために使う）
	/// @return 試合中なら true
	bool IsPlaying(void) const;

	/// @brief 画面に出す残り秒数を取得する（No.15 の表示用）
	/// @return 残り秒数（切り上げ。時間切れで 0）
	int GetRemainingSeconds(void) const;
	/// @brief 操作できるようになってからの経過秒数を取得する
	float GetElapsedSeconds() const { return m_Match.GetTimer().Duration - m_Match.GetTimer().Remaining; }

	/// @brief 得点を取得する（No.15 の表示用）
	/// @param slot 人のスロット番号（0〜3）
	int GetScore(int slot) const;

	/// @brief 試合の状態を取得する（No.15 の表示用）
	/// @return カウントダウン中か、試合中か、時間切れか
	MATCH_STATE GetState(void) const;

	/// @brief 開始のカウントダウンで、今出す合図を取得する
	MATCH_SIGN GetSign(void) const { return m_Match.GetSign(); }

private:
	int GetTotalScore() const;
	void Start(bool countdown); // 今のルールの制限時間で始める
	GAME_RULE m_Rule = GAME_RULE_DEBUG;
	bool m_Demo = false; // 展示試合の時間を使うか
	MatchCalc m_Match = {};
	const FighterManager* m_Fighters = nullptr;
	ArmManager* m_Arms = nullptr;
};

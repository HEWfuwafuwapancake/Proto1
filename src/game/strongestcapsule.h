#pragma once

#include "physics/strongestcalc.h"
#include "audio/toysoundcalc.h"

class ArmManager;
class FighterManager;
class Stage;

/// @file strongestcapsule.h
/// @brief GAME の試合の残り60秒からマップ中央に1つだけ出る、最強アームのカプセル（持ち主がやられたら出直す）

/// @brief 最強カプセルの出現・取得（両手を最強アームにする）・描画をまとめる
class StrongestCapsule
{
public:
	/// @brief 置き場所を探すステージを受け取る
	/// @param stage ステージ
	void Initialize(const Stage& stage);
	/// @brief 試合の始めに、まだ出していない状態へ戻す
	void Reset();
	/// @brief ステージの参照を外す
	void Finalize();
	/// @brief 残り60秒から、誰も最強アームを持っていなければ出し、最初に触れた人（復活待ち・つかまれている人とダミーは除く）の両手を最強アームにする
	/// @param fighters 体の管理（触れたかを調べ、出現・取得の光を出す）
	/// @param arms スロットごとの腕（FIGHTER_COUNT 個の配列）
	/// @param remainingSeconds 画面に出す残り秒数
	void Update(FighterManager& fighters, ArmManager* arms, int remainingSeconds);
	/// @brief 出ていれば、王冠付きカプセル・上へ伸びる光を描く
	void Draw(const ArmManager& arms) const;
	/// @brief 王冠付きカプセルと上へ伸びる光を、指定の場所に描く（練習場に置く最強カプセルにも使う）
	/// @param arms 中に入れる腕のモデルを持つ腕
	/// @param position 置き場所（床の上面の点）
	static void DrawAt(const ArmManager& arms, const VEC3& position);
	/// @brief 初出現を進め、試合を止める間だけ true を返す
	bool StepIntro(int seconds);
	/// @brief 初出現のコマ番号（通常時は0）
	int GetIntroFrame() const { return m_Calc.GetIntroFrame(); }
	/// @brief 柱と拡大が終わるコマ
	static constexpr int GROW_FRAMES = 18;
	/// @brief 初出現を描く（calm が true：光を抑える、false：通常）
	void DrawIntro(const ArmManager& arms, bool calm) const;
	/// @brief 拾えるカプセルが出ているなら true を返す
	bool IsActive() const { return m_Calc.IsActive(); }
	/// @brief カプセルの置き場所（床の上面の点）を取得する
	const VEC3& GetPosition() const { return m_Calc.GetPosition(); }

private:
	static void DrawCrown(const ArmManager& arms, const VEC3& position, float height, float scale);
	const Stage* m_Stage = nullptr;
	StrongestCapsuleCalc m_Calc;
	ToySpawnCue m_Cue;
	float m_SparkleSeconds = 0.0f; // 上へ昇る粒を次に出すまでの秒（見た目だけ）
};

#pragma once

#include "physics/capsulecalc.h"

struct ID3D11ShaderResourceView;
class ArmManager;
class FighterManager;
class Stage;
struct ID3D11ShaderResourceView;

/// @brief GAME で拾う腕カプセルの配置・装備・描画をまとめる
class ArmCapsule
{
public:
	/// @brief 配置先のステージを受け取る
	void Initialize(const Stage& stage);
	/// @brief 試合の種を受け取り、カプセルを最初の配置に戻す
	void Reset(uint32_t seed);
	/// @brief 練習用の固定カプセルを用意する
	void ResetTutorial();
	/// @brief 練習用の取得と復活を処理する（取得した腕の番号、なければ-1）
	int UpdateTutorial(FighterManager& fighters, ArmManager& arms);
	/// @brief 次の試合の最初の個数と出現間隔の秒を設定する
	void SetAmount(int initialCount, double spawnSeconds) { m_Calc.SetAmount(initialCount, spawnSeconds); }
	/// @brief 配置を消し、ステージの参照を外す
	void Finalize();
	/// @brief カプセルを出現させ、触れた人の空いている手に腕を装備する
	/// @param fighters 全員の体
	/// @param arms 全員の腕
	/// @param remainingSeconds 試合の残り秒数（最強カプセルが出る残り時間からは、出る速さを上げる）
	void Update(FighterManager& fighters, ArmManager* arms, int remainingSeconds);
	/// @brief 配置の一覧を取得する（Active の枠だけが拾える。CPU が拾いに行く先を探すのに使う）
	const std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY>& GetItems() const { return m_Calc.GetItems(); }
	/// @brief 有効なカプセルを種類ごとの色で描く
	void Draw(const ArmManager& arms) const;

	/// @brief 通常・最強の共通外装と回転する装備を描く（type は通常8種または最強）
	static void DrawShell(const ArmManager& arms, int type, const VEC3& center, float radius);

private:
	static constexpr int TUTORIAL_COUNT = ArmCapsuleCalc::TYPE_COUNT + 1; // 練習場に置く数（通常の腕と最強アーム）
	ID3D11ShaderResourceView* m_Icons[ArmCapsuleCalc::TYPE_COUNT]{};
	const Stage* m_Stage = nullptr;
	ArmCapsuleCalc m_Calc;
	std::array<bool, ArmCapsuleCalc::CAPACITY> m_Shown{}; // 出現演出を出した枠
	float m_TutorialRespawn[ArmCapsuleCalc::CAPACITY]{}; // 練習場で、拾われた枠がもう一度出るまでの秒数
};

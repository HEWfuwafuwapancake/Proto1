#pragma once

#include "game/arm.h"
#include "physics/collision.h"
#include "physics/strongestcalc.h"

/// @file arm_strongest.h
/// @brief 最強アーム（試合の残り30秒に出る特別な腕）の入力・地砕き突進・異空間の巨大拳と描画

/// @brief 単押しで両拳を叩き付けながら突進し、長押しで右後ろに開いた輪から巨大な拳を打ち込む腕（耐久なし。試合が終わるまで残る）
class StrongestArm : public Arm
{
public:
	/// @brief 待機状態にする（モデルはないので読み込まない）
	/// @param hand 左 0・右 1
	/// @param links 腕が使うゲームの部品への参照
	StrongestArm(int hand, const ARM_LINKS& links);
	/// @brief 突進・急降下・構え・拳・硬直を進め、当たりを調べて効かせる
	/// @param input このフレームの腕の入力（単押しで突進、長押しで巨大拳）
	void Update(const ARM_INPUT& input) override;
	/// @brief 金色の仮の腕と、構え中の輪・巨大な腕・拳を描画する
	void Draw() override;
	/// @brief 待機へ戻す（構えの途中なら拳を出さない）
	void Reset() override;
	/// @brief 待機以外なら true を返す
	bool IsActive() const override;
	/// @brief 中間ロックの強さを取得する（ソフトロックの相手へカメラを寄せる強さ）
	float GetCameraAssist() const override;
	/// @brief 敵をつかまないので、常に false を返す
	bool IsHolding() const override;
	/// @brief 構えの間は歩く速さを 30% にする
	float GetMoveScale() const override;
	/// @brief 巨大拳を撃ってから硬直が終わるまで、ジャンプをできなくする
	bool BlocksJump() const override;
	/// @brief 巨大拳を撃ってから硬直が終わるまでと突進の間、ダッシュをできなくする
	bool BlocksDash() const override;
	/// @brief 地上の突進の間のワールド速度を取得する（それ以外はゼロ）
	VEC3 GetRushVelocity() const override;
	/// @brief 空中の単押しで急降下している間、体を真下へ速く落とす（体の移動はふつうの計算に任せるので false を返す）
	/// @param body 体の計算
	/// @param pressed この腕のボタンを押した瞬間か（使わない）
	/// @param dt 1フレームの秒数
	bool StepBodyMotion(PlayerBodyCalc& body, bool pressed, float dt) override;

private:
	enum class State { Idle, Dive, Rush, RushRecover, Charge, Fist, FistRecover };
	void StartRush();
	void UpdateRush(float dt);
	void FireFist();
	void UpdateFist(float dt);
	void HitTarget(int target, const VEC3& flat, float up, float damage, float power, bool heavy);
	VEC3 GetRingCenter() const; // 体の右後ろの、輪の中心
	void ShowRing(const VEC3& center, const VEC3& facing, float radius) const; // F8 の表示に輪を水色の十字で出す
	VEC3 GetMoveWish() const; // 移動の入力のワールドの水平の向き（入力がなければゼロ）
	State m_State = State::Idle;
	float m_Time = 0.0f; // 今の状態に入ってからの秒数
	VEC3 m_RushBase = { 0.0f, 0.0f, 1.0f }; // 突進を始めたときの水平の向き
	VEC3 m_RushDirection = { 0.0f, 0.0f, 1.0f }; // 今の突進の水平の向き（入力で左右 20° まで曲がる）
	STRONGEST_FIST_PATH m_FistPath{}; // 撃った巨大拳の通り道
	HitRecord m_Hits; // 1回の突進・1回の拳で同じ相手に2回当てない記録
	float m_Straighten = 0.0f; // 描画だけのまっすぐ度（0：待機、1：攻撃の向き）
};

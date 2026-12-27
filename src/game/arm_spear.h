#pragma once

#include "game/arm.h"
#include "physics/spearcalc.h"

/// @file arm_spear.h
/// @brief 片手の槍の3段連撃、跳躍と急降下、見た目

/// @brief 単押しでカラドボルグ、長押しからの跳躍と再押下でゲイボルグを出す腕
class SpearArm : public Arm
{
public:
	/// @brief 仮の腕モデルを読み、待機状態にする
	/// @param hand 左 0・右 1
	/// @param links 腕が使うゲームの部品への参照
	SpearArm(int hand, const ARM_LINKS& links);
	/// @brief 連撃と長押しの入力、攻撃と耐久を更新する
	void Update(const ARM_INPUT& input) override;
	/// @brief 槍、腕、構え中の軌道と着地予測を描画する
	void Draw() override;
	/// @brief 表彰台のポーズに合わせて装備本体だけを描く
	void DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3& tip, float size) const override;
	/// @brief 中断した攻撃の耐久を精算し、待機に戻す
	void Reset() override;
	/// @brief 連撃、長押しの構え、跳躍・急降下のいずれかなら true
	bool IsActive() const override;
	/// @brief 敵を保持する技がないので false
	bool IsHolding() const override { return false; }
	/// @brief 次の段または最初の単押しを受け付けられるなら true
	bool CanTakeTap() const override;
	/// @brief 跳躍・急降下中は反対の手の入力を止めるので true
	bool LocksOtherHand() const override { return m_Flying; }
	/// @brief 長押しが発動すると跳躍を始められるなら true
	bool WillLockOtherHandOnHoldTrigger() const override;
	/// @brief 跳躍・急降下中の体を1フレーム動かし、着地・衝突を記録する
	/// @param body 移動を適用する体
	/// @param pressed ボタンの押下を設定する（true：このフレームに押した、false：新しい押下なし）
	/// @param dt 1フレームの秒数
	bool StepBodyMotion(PlayerBodyCalc& body, bool pressed, float dt) override;
	/// @brief 構え中は歩く速さ30%、跳躍中は通常移動を止める
	float GetMoveScale() const override;
	/// @brief 跳躍・急降下中は通常ジャンプを止めるので true
	bool BlocksJump() const override { return m_Flying; }
	/// @brief 踏み込み・跳躍・急降下の間はダッシュを止めるので true
	bool BlocksDash() const override { return m_Lunging || m_Flying; }
	/// @brief 連撃の踏み込みの水平速度を取得する
	VEC3 GetRushVelocity() const override;
	/// @brief 連撃と跳躍・急降下の仮の攻撃姿勢を取得する
	ARM_BODY_CLIP GetBodyClip() const override;

private:
	void StartThrust();
	void CheckThrust(bool entered);
	void StepLunge();
	void StartFlight();
	void FinishFlight();
	void Consume(ARM_COST_ITEM item);
	VEC3 GetFlightAim() const;
	VEC3 GetFeet() const;
	void DrawPreview() const;
	SpearThrustCalc m_Thrust;
	SPEAR_FLIGHT m_Flight{};
	SPEAR_FLIGHT_STEP m_FlightStep{};
	SPEAR_PREVIEW m_Preview{};
	bool m_Charging = false;
	SeVoice m_DiveSe;
	bool m_Flying = false;
	bool m_UseConsumed = true;
	bool m_Lunging = false;
	VEC3 m_Direction{ 0.0f, 0.0f, 1.0f };
	VEC3 m_StrikeDirection{ 0.0f, 0.0f, 1.0f };
	void DrawSpear(const VEC3& wrist, const VEC3& direction, float front, float size) const;
	int m_ArmModel = -1;
	int m_GuardModel = -1;
	int m_LanceModel = -1;
	float m_Straighten = 0.0f;
	float m_Extend = 0.0f;
};

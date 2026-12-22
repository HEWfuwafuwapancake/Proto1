#pragma once

/// @brief 片手の腕に渡す1フレーム分の入力
struct ARM_INPUT
{
	bool Tap = false; ///< 長押しになる前に離したフレーム（腕が動作中なら、受け付けられるようになったフレーム）だけ true
	bool HoldStarted = false; ///< 長押しに達したフレーム（腕が動作中なら、受け付けられるようになったフレーム）だけ true
	bool HoldTriggered = false; ///< 長押し中にボタンを離したか、構えの上限に達したフレームだけ true
	bool Pressed = false; ///< ボタンを押している間は true
	float PressSeconds = 0.0f; ///< 今の押下が続いた秒数（離したフレームは直前までの秒数）
};

/// @brief 長押しのため時間と、その時間を数え始める時点
struct ARM_HOLD_TIMING
{
	float ChargeSeconds = 0.0f; ///< 最大ためまでの秒数（ため段階なしは0）
	bool ChargeFromPress = false; ///< true：押し始めから数える、false：長押しが始まってから数える
};

/// @brief 腕のボタンの押下から単押しと長押しを判定する（DirectX・Windows なし）
class ArmPressCalc
{
public:
	/// @brief 押下の判定と覚えている単押しを取り消し、次の押下に備える
	/// @param pressed 現在のボタンの状態（true：一度離すまで開始しない、false：次に押すと開始する）
	void Reset(bool pressed = false);
	/// @brief 未発動の長押しを構えているなら true
	bool IsHolding() const { return m_State == State::Holding; }
	/// @brief 構え中の長押しの、ためた割合を取得する（HUD のゲージに使う）
	/// @return 0（ため始め）〜1（最大まで溜めた）。長押しを構えていないか、ため段階がない腕なら -1
	float GetChargeRatio() const;
	/// @brief 構え中の長押しがこのフレームの離しまたは時間切れで発動するなら true（計算状態は進めない）
	/// @param pressed ボタンの状態（true：押している、false：離している）
	/// @param dt 1フレームの秒数
	bool WillTriggerHold(bool pressed, float dt) const;
	/// @brief 片手分の入力を1フレーム進める
	/// @param pressed 現在のボタンの状態（true：押している、false：離している）
	/// @param dt 1フレームの秒数
	/// @param canTap 単押しの受け付けを設定する（true：すぐ渡す、false：少しの間覚えておき、受け付けられたら渡す）
	/// @param canHold 長押しの受け付けを設定する（true：すぐ渡す、false：押し続けている間は待ち、受け付けられたら渡す）
	/// @param timing 長押しのため時間と起点
	ARM_INPUT Step(bool pressed, float dt, bool canTap = true, bool canHold = true, ARM_HOLD_TIMING timing = {});

private:
	enum class State { Idle, Timing, HoldWaiting, Holding, WaitForRelease };
	State m_State = State::Idle;
	double m_PressSeconds = 0.0;
	double m_HoldDeadline = 0.0; // 押し始めから数えた発動期限。
	double m_TapBuffer = 0.0; // 渡せなかった単押しを覚えている残りの秒数。
	double m_ChargeStart = 0.0; // ためを数え始めた、押し始めからの秒数。
	double m_ChargeSeconds = 0.0; // 最大ためまでの秒数（ため段階なしは0）。
};

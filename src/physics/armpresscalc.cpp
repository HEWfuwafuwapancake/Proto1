#include "physics/armpresscalc.h"

// 調整用の値
static constexpr double HOLD_SECONDS = 0.25; // これより短く離すと単押し、押し続けると長押し。
static constexpr double FULL_HOLD_SECONDS = 2.0; // 最大までためたあと、構えを維持できる秒数。
static constexpr double TAP_BUFFER_SECONDS = 0.2; // 腕の動作中に押した単押しを覚えておく秒数。
static constexpr double TIME_EPSILON = 0.00001; // 1/60 秒を足し続けたときの丸め誤差だけを吸収する。

void ArmPressCalc::Reset(bool pressed)
{
	m_State = pressed ? State::WaitForRelease : State::Idle;
	m_PressSeconds = 0.0;
	m_HoldDeadline = 0.0;
	m_TapBuffer = 0.0;
}

float ArmPressCalc::GetChargeRatio() const
{
	if (!IsHolding() || m_ChargeSeconds <= 0.0) return -1.0f;
	const double ratio = (m_PressSeconds - m_ChargeStart + TIME_EPSILON) / m_ChargeSeconds;
	return static_cast<float>(ratio < 0.0 ? 0.0 : (ratio > 1.0 ? 1.0 : ratio));
}

bool ArmPressCalc::WillTriggerHold(bool pressed, float dt) const
{
	return IsHolding() && (!pressed || m_PressSeconds + dt + TIME_EPSILON >= m_HoldDeadline);
}

ARM_INPUT ArmPressCalc::Step(bool pressed, float dt, bool canTap, bool canHold, ARM_HOLD_TIMING timing)
{
	ARM_INPUT input{};
	input.Pressed = pressed;
	m_TapBuffer = m_TapBuffer > dt ? m_TapBuffer - dt : 0.0;
	if (!pressed) {
		if (m_State == State::Timing) m_TapBuffer = TAP_BUFFER_SECONDS;
		input.HoldTriggered = WillTriggerHold(false, dt);
		input.PressSeconds = static_cast<float>(m_PressSeconds);
		m_State = State::Idle;
		m_PressSeconds = 0.0;
	}
	else if (m_State != State::WaitForRelease) {
		m_PressSeconds += dt;
		input.PressSeconds = static_cast<float>(m_PressSeconds);
		if (m_State == State::Idle) m_State = State::Timing;
		if (m_State == State::Timing && m_PressSeconds + TIME_EPSILON >= HOLD_SECONDS) m_State = State::HoldWaiting;
		if (m_State == State::HoldWaiting && canHold) {
			input.HoldStarted = true;
			m_State = State::Holding;
			const double chargeStart = timing.ChargeFromPress ? 0.0 : m_PressSeconds;
			m_HoldDeadline = chargeStart + timing.ChargeSeconds + FULL_HOLD_SECONDS;
			m_ChargeStart = chargeStart;
			m_ChargeSeconds = timing.ChargeSeconds;
			m_TapBuffer = 0.0;
		}
		if (WillTriggerHold(true, 0.0f)) {
			input.HoldTriggered = true;
			m_State = State::WaitForRelease;
		}
	}
	if (m_TapBuffer > 0.0 && canTap) {
		input.Tap = true;
		m_TapBuffer = 0.0;
	}
	return input;
}

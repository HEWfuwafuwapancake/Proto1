#include "physics/matchcalc.h"
#include <math.h>


/*------------------------------------------------------------------------------
	調整用の値
------------------------------------------------------------------------------*/
static constexpr float SIGN_SECONDS = 1.0f;	// 合図（数字なし・3・2・1・はじめ！）を1つ出しておく秒数
static constexpr int COUNTDOWN_SIGNS = MATCH_SIGN_GO - MATCH_SIGN_READY;	// 「はじめ！」の前の合図の数（数字なし・3・2・1）
static constexpr float TIME_EPSILON = 1.0e-4f;	// 1/60 秒を足し続けたときの丸め誤差で、切り替わりが1フレーム遅れないようにする


void MatchCalc::Start(float seconds, int outCount, bool countdown)
{
	m_State = countdown ? MATCH_STATE_COUNTDOWN : MATCH_STATE_PLAYING;
	TimerStart(m_Countdown, countdown ? SIGN_SECONDS * COUNTDOWN_SIGNS : 0.0f);
	TimerStart(m_Go, 0.0f);
	TimerStart(m_Timer, seconds);
	m_Score = 0;
	m_LastOutCount = outCount;
}

MATCH_EVENT MatchCalc::Step(float dt, int outCount)
{
	if (m_State == MATCH_STATE_COUNTDOWN) {
		TimerUpdate(m_Countdown, dt);
		if (TimerGetRemaining(m_Countdown) > TIME_EPSILON) return MATCH_EVENT_NONE;
		m_State = MATCH_STATE_PLAYING;
		TimerStart(m_Go, SIGN_SECONDS);
		return MATCH_EVENT_STARTED;
	}
	if (m_State != MATCH_STATE_PLAYING) {
		return MATCH_EVENT_NONE;
	}

	// 前のフレームから増えた分だけ得点（時間切れと同じフレームの場外も入る）
	MATCH_EVENT event = MATCH_EVENT_NONE;
	if (outCount > m_LastOutCount) {
		m_Score += outCount - m_LastOutCount;
		event = MATCH_EVENT_SCORED;
	}
	m_LastOutCount = outCount;

	TimerUpdate(m_Go, dt);
	TimerUpdate(m_Timer, dt);
	if (TimerIsFinished(m_Timer)) {
		m_State = MATCH_STATE_FINISHED;
		event = MATCH_EVENT_TIME_UP;
	}
	return event;
}

MATCH_SIGN MatchCalc::GetSign() const
{
	if (m_State == MATCH_STATE_COUNTDOWN) {
		const float elapsed = m_Countdown.Duration - TimerGetRemaining(m_Countdown);
		return static_cast<MATCH_SIGN>(MATCH_SIGN_READY + static_cast<int>((elapsed + TIME_EPSILON) / SIGN_SECONDS));
	}
	return m_State == MATCH_STATE_PLAYING && TimerGetRemaining(m_Go) > TIME_EPSILON ? MATCH_SIGN_GO : MATCH_SIGN_NONE;
}

int MatchCalc::GetDisplaySeconds() const
{
	// 浮動小数点の誤差で 90.0000001 → 91 にならないよう、少しだけ引いてから切り上げる
	return (int)ceilf(TimerGetRemaining(m_Timer) - 1.0e-4f);
}

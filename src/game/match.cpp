#include "game/match.h"
#include "core/debug_ostream.h"
#include "core/gametime.h"
#include "game/fightermanager.h"
#include "game/arm.h"
#include "input/pad.h"

#ifdef _DEBUG
#include <iostream>
#endif


/*------------------------------------------------------------------------------
	調整用の値
------------------------------------------------------------------------------*/
static constexpr float GAME_MATCH_SECONDS = 180.0f;	// GAME の制限時間（秒）
static constexpr float DEBUG_MATCH_SECONDS = 90.0f;	// DEBUG の制限時間（秒）
static constexpr float DEMO_SECONDS = 75.0f; // 開始15秒で最強カプセルを見せる


void Match::Start(bool countdown)
{
	m_Match.Start(m_Demo ? DEMO_SECONDS : (m_Rule == GAME_RULE_GAME ? GAME_MATCH_SECONDS : DEBUG_MATCH_SECONDS), GetTotalScore(), countdown);
}

void Match::SkipCountdown(void)
{
	Start(false);
}

void Match::StartTutorial()
{
	m_Match.Start(60.0f, GetTotalScore(), false);
}

void Match::Reset(bool demo)
{
	m_Demo = demo;
	Start(true);
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const int device = m_Fighters->GetFighter(slot).GetDevice();
		PadRumble(device == VERSUS_DEVICE_COMBINED ? 0 : device, 0.0f, 0.0f, 0.0f);
	}
}

void Match::Finalize(void)
{

}

void Match::Update(void)
{
	// KOの持ち主はVersusCalcに任せ、MatchCalcは合計の増分と時間を扱う。
	const MATCH_EVENT event = m_Match.Step(GameTimeGetDeltaTime(), GetTotalScore());
#ifdef _DEBUG
	if (event == MATCH_EVENT_SCORED) {
		hal::dout << "試合：得点 " << m_Match.GetScore() << std::endl;
	}
#endif
	if (event == MATCH_EVENT_STARTED) {
		// カウントダウン中から押しっぱなしのボタンでは攻撃を始めず、押し直すまで待つ。
		for (int i = 0; i < FIGHTER_COUNT; ++i) m_Arms[i].Reset();
	}
	if (event == MATCH_EVENT_TIME_UP) {
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const int device = m_Fighters->GetFighter(slot).GetDevice();
			PadRumble(device == VERSUS_DEVICE_COMBINED ? 0 : device, 0.0f, 0.0f, 0.0f);
		}
		// つかんでいる敵を離してから止める
		for (int i = 0; i < FIGHTER_COUNT; ++i) {
			if (m_Fighters->GetFighter(i).IsHuman()) m_Arms[i].Reset();
		}
#ifdef _DEBUG
		hal::dout << "試合：時間切れ（得点 " << m_Match.GetScore() << "）" << std::endl;
#endif
	}
}

bool Match::IsPlaying(void) const
{
	return m_Match.GetState() == MATCH_STATE_PLAYING;
}

int Match::GetRemainingSeconds(void) const
{
	return m_Match.GetDisplaySeconds();
}

int Match::GetScore(int slot) const
{
	return m_Fighters->GetScore(slot);
}

int Match::GetTotalScore() const
{
	int total = 0;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) total += m_Fighters->GetScore(slot);
	return total;
}

MATCH_STATE Match::GetState(void) const
{
	return m_Match.GetState();
}

void Match::Initialize(const FighterManager& fighters, ArmManager* arms)
{
	m_Fighters = &fighters;
	m_Arms = arms;
	Reset();
}

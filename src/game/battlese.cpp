#include "game/battlese.h"
#include "audio/toysoundcalc.h"
#include "core/gametime.h"
#include "game/arm.h"
#include "game/strongestcapsule.h"
#include "game/armcapsule.h"
#include "game/camera.h"
#include "game/match.h"
#include "game/stage.h"

/*------------------------------------------------------------------------------
	調整用の値
------------------------------------------------------------------------------*/
// STAGE_MAP の順。郵便局の見た目は子供部屋。
static constexpr SE_ID AMBIENT[] = {
	SE_AMBIENT_ROOM, SE_AMBIENT_MARKET, SE_AMBIENT_CITY, SE_AMBIENT_ARENA, SE_AMBIENT_STATION, SE_AMBIENT_ISLAND
};
static_assert(sizeof(AMBIENT) / sizeof(AMBIENT[0]) == STAGE_MAP_COUNT, "マップ別の環境音");
// マップごとの曲（STAGE_MAP の順。廃駅と浮島は曲がまだない）。
static constexpr BATTLE_SONG SONGS[] = {
	BATTLE_SONG_POST_OFFICE, BATTLE_SONG_WORKSHOP, BATTLE_SONG_NEON, BATTLE_SONG_COLISEUM, BATTLE_SONG_NONE, BATTLE_SONG_NONE
};
static_assert(sizeof(SONGS) / sizeof(SONGS[0]) == STAGE_MAP_COUNT, "マップ別の曲");
static constexpr int TIME_WARN_SECONDS = 10; // 残りがこの秒数以下になったら、1秒ごとに警告の音
static constexpr float LOCK_SE_SECONDS = 0.15f; // ロックの相手が替わってから、この秒数続いたら音で知らせる
static constexpr float STEP_DISTANCE = 1.6f; // 地上を走って、この距離ごとに足音を1回（走る速さ 6 で 1秒に約4回）
static constexpr float STEP_MIN_MOVE = 0.01f; // 1フレームにこれより動いていなければ、足音の距離を数えない
static constexpr float STEP_MAX_MOVE = 1.0f; // 1フレームにこれより大きく動いたら（ワープ・復活など）、足音の距離を数えない
static constexpr float DANGER_PERCENT = 150.0f; // % がこれを越えた瞬間に「危ない」の音
static constexpr float PLATFORM_PASS_MARGIN = 0.05f; // 高台の上の面を下から越えたと見る、上の面からの余裕

void BattleSe::Reset()
{
	m_Ambient.Stop();
	SeStopBattleSong();
	m_SongStarted = false;
	m_Clock.Stop();
	m_Accent.Stop();
	m_Strong.Stop();
	m_Aura.Stop();
	m_Leaders = 0;
	m_Started = false;
	m_Sign = MATCH_SIGN_NONE;
	m_Remaining = -1;
	m_Finished = false;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		m_Falling[slot].Stop();
		m_Strain[slot].Stop();
		m_BurnSe[slot].Stop();
		m_StunSe[slot].Stop();
		m_Slots[slot] = {};
	}
	for (bool& active : m_CapsuleActive) active = false;
}

void BattleSe::PlayForListener(int slot, SE_ID id) const
{
	if (SeIsListener(slot)) SePlay(id);
}

void BattleSe::Update(bool inMatch, const FighterManager& fighters, const Camera* cameras, const Match& match,
	const ArmCapsule& capsules, const Stage& stage, const StrongestCapsule& strongest, const ArmManager* arms)
{
	if (!inMatch) {
		// 試合の外では、燃えている音を止め、次に試合へ入ったときに今の状態から数える。
		if (m_Started) Reset();
		return;
	}
	const bool finished = match.GetState() == MATCH_STATE_FINISHED;
	// 「はじめ！」と同時に、マップの曲を流し始める（時間切れ・試合の外では Reset が止める）。
	if (!m_SongStarted && match.GetState() == MATCH_STATE_PLAYING) {
		m_SongStarted = true;
		SePlayBattleSong(SONGS[stage.GetMap()]);
	}
	const int remaining = match.GetRemainingSeconds();
	// HUD と同じく、残り30秒から同点の首位も含めて1回だけ知らせる。
	unsigned leaders = 0;
	if (remaining <= 30) {
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			if (fighters.IsScoreLeader(slot)) leaders |= 1u << slot;
		}
	}
	if (m_Started && !finished && leaders && leaders != m_Leaders && m_Leaders) {
		SE_ID cue = SE_MATCH_CROWN;
		for (int i = 0; i < FIGHTER_COUNT; ++i) {
			if (!SeIsListener(i)) continue;
			const unsigned bit = 1u << i;
			if (leaders == bit) {
				cue = SE_MATCH_OVERTAKE;
				break;
			}
			if ((m_Leaders & bit) && !(leaders & bit)) cue = SE_MATCH_DROP;
		}
		SePlay(cue);
	}
	m_Leaders = leaders;
	// 開始のカウントダウン：画面の「3」「2」「1」「はじめ！」が出た瞬間に1回ずつ鳴らす。
	const MATCH_SIGN sign = match.GetSign();
	if (sign != m_Sign) {
		m_Sign = sign;
		if (sign == MATCH_SIGN_3) SePlay(SE_MATCH_THREE);
		else if (sign == MATCH_SIGN_2) SePlay(SE_MATCH_TWO);
		else if (sign == MATCH_SIGN_1) SePlay(SE_MATCH_ONE);
		else if (sign == MATCH_SIGN_GO) SePlay(SE_MATCH_GO);
	}
	if (!m_Started) {
		// 始めのフレームは、今の状態を覚えるだけにする（得点・ロックオンなどを鳴らさない）。
		m_Started = true;
		if (!finished) {
			m_Ambient.PlayAmbient(AMBIENT[stage.GetMap()]);
		}
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const Fighter& fighter = fighters.GetFighter(slot);
			const XMFLOAT3 p = fighter.GetPosition();
			SLOT_STATE& state = m_Slots[slot];
			state.Active = fighter.IsActive();
			const bool listener = SeIsListener(slot);
			state.LockTarget = listener ? cameras[slot].GetTarget() : -1;
			state.Stun = fighter.IsStatus(STATUS_STUN);
			state.Slow = fighter.IsStatus(STATUS_SLOW);
			state.Thorn = fighter.IsStatus(STATUS_THORN);
			state.Hidden = fighter.IsStatus(STATUS_HIDDEN);
			state.Burn = false;
			state.Held = fighter.IsHeld();
			state.Percent = fighter.GetPercent();
			state.Score = fighters.GetScore(slot);
			state.Feet = { p.x, p.y, p.z };
			state.StepDistance = 0.0f;
		}
		for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) m_CapsuleActive[i] = capsules.GetItems()[i].Active;
		m_Remaining = remaining;
		m_Finished = finished;
		return;
	}
	// 新しい秒に入った時だけ、共通の演出音を一度鳴らす。
	if (!finished && remaining != m_Remaining) {
		if (ToyTimeCue(m_Remaining, remaining, 30)) SePlay(SE_MATCH_LAST30);
		if (ToyTimeCue(m_Remaining, remaining, 5)) m_Clock.Play(SE_MATCH_CLOCK, 0.48f);
		if (remaining > 10 && remaining < m_Remaining && remaining % 13 == 4) {
			static constexpr SE_ID room[] = { SE_AMBIENT_CLOCK, SE_AMBIENT_BLOCKS, SE_AMBIENT_WINDUP,
				SE_AMBIENT_BIRDS, SE_AMBIENT_CURTAIN, SE_AMBIENT_MUSICBOX };
			const SE_ID accents[] = { room[(remaining / 13) % 6], SE_AMBIENT_CHATTER, SE_AMBIENT_TRAFFIC,
				SE_COUNT, remaining % 2 ? SE_AMBIENT_TRAIN : SE_AMBIENT_BEAM, SE_AMBIENT_GUST };
			static_assert(sizeof(accents) / sizeof(accents[0]) == STAGE_MAP_COUNT);
			const SE_ID accent = accents[stage.GetMap()];
			if (accent != SE_COUNT) m_Accent.Play(accent, 0.64f);
		}
	}
	// 残り時間の警告と時間切れ。
	if (!finished && remaining != m_Remaining && remaining > 0 && remaining <= TIME_WARN_SECONDS) {
		SePlay(remaining == 3 ? SE_MATCH_TICK3 : remaining == 2 ? SE_MATCH_TICK2 : remaining == 1 ? SE_MATCH_TICK1 : SE_MATCH_TIME_WARN);
	}
	if (finished && !m_Finished) {
		Reset();
		m_Started = true;
		SePlay(SE_MATCH_FINISH);
		SePlay(SE_MATCH_TAIL, 0.48f);
	}
	m_Remaining = remaining;
	m_Finished = finished;
	if (finished) return;
	if (strongest.IsActive()) m_Strong.KeepAt(SE_STRONG_IDLE, strongest.GetPosition(), -1, 0.48f);
	else m_Strong.Stop();
	int holder = -1;
	bool scored = false;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (arms[i].IsUnbreakable(0) || arms[i].IsUnbreakable(1)) holder = i;
		if (fighters.GetScore(i) > m_Slots[i].Score) scored = true;
	}
	if (holder >= 0) m_Aura.KeepAt(SE_STRONG_AURA, fighters.GetBodyPoint(holder, 0.5f), holder, 0.36f);
	else m_Aura.Stop();
	if (scored && AMBIENT[stage.GetMap()] == SE_AMBIENT_ARENA && !m_Accent.IsPlaying())
		m_Accent.Play(SE_AMBIENT_CHEER, 0.57f);
	// 腕カプセルが足場に出てきた。
	for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
		const ARM_CAPSULE_ITEM& item = capsules.GetItems()[i];
		if (item.Active && !m_CapsuleActive[i]) SePlayAt(SE_CAPSULE_APPEAR, item.Position, -1);
		m_CapsuleActive[i] = item.Active;
	}
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) UpdateSlot(slot, fighters, cameras[slot], stage);
}

void BattleSe::UpdateSlot(int slot, const FighterManager& fighters, const Camera& camera, const Stage& stage)
{
	const Fighter& fighter = fighters.GetFighter(slot);
	SLOT_STATE& state = m_Slots[slot];
	const XMFLOAT3 p = fighter.GetPosition();
	const VEC3 feet{ p.x, p.y, p.z };
	const bool active = fighter.IsActive();

	// 得点（決めた人）と、自分が場外になった（その人）。
	const int score = fighters.GetScore(slot);
	// 復活までを連続撃破の区切りにする。複数人の同時撃破も一度だけ鳴らす。
	if (score > state.Score) {
		const int gained = score - state.Score;
		state.Streak += gained;
		static constexpr SE_ID cues[] = { SE_COUNT, SE_MATCH_KO, SE_MATCH_DOUBLE, SE_MATCH_TRIPLE,
			SE_MATCH_MULTI, SE_MATCH_SIMUL2, SE_MATCH_SIMUL3 };
		PlayForListener(slot, cues[static_cast<int>(ToyKnockoutCue(gained, state.Streak))]);
	}
	if (!active) state.Streak = 0;
	state.Score = score;
	if (state.Active && !active) PlayForListener(slot, SE_MATCH_LOSE);

	// ロックオン（この PC で遊ぶ人だけ。ほかの人のカメラは動かしていない）。
	// ソフト・ハードの切り替えの音は鳴らさない（レーザーを溜めるたびに鳴るため。状態の名前も出さない）。
	const bool listener = SeIsListener(slot);
	const int target = listener ? camera.GetTarget() : -1;
	// 画面の端や柱の陰での短い出入りでは鳴らさず、替わった相手が少し続いたら知らせる。
	if (!listener || target == state.LockTarget) {
		state.LockTarget = target;
		state.LockPendingSeconds = 0.0f;
	}
	else {
		if (target != state.LockPending) state.LockPendingSeconds = 0.0f;
		state.LockPending = target;
		state.LockPendingSeconds += GameTimeGetDeltaTime();
		if (state.LockPendingSeconds >= LOCK_SE_SECONDS) {
			SePlay(state.LockTarget < 0 ? SE_LOCK_ON : target < 0 ? SE_LOCK_OFF : SE_LOCK_CHANGE);
			state.LockTarget = target;
			state.LockPendingSeconds = 0.0f;
		}
	}

	// つかまれた（つかまれた人に聞こえる）。
	const bool held = fighter.IsHeld();
	if (held && !state.Held) PlayForListener(slot, SE_GRABBED);
	state.Held = held;
	if (active && held) m_Strain[slot].KeepAt(SE_TENTACLE_STRAIN, feet, slot, 0.43f);
	else m_Strain[slot].Stop();

	// しびれ・燃える。
	const bool stun = fighter.IsStatus(STATUS_STUN);
	if (stun && !state.Stun) SePlayAt(SE_STUN_ON, feet, slot);
	else if (!stun && state.Stun && active) SePlayAt(SE_STUN_OFF, feet, slot);
	state.Stun = stun;
	if (stun) m_StunSe[slot].KeepAt(SE_STUN_LOOP, feet, slot, 0.25f);
	else m_StunSe[slot].Stop();
	const bool slow = fighter.IsStatus(STATUS_SLOW);
	const bool hidden = fighter.IsStatus(STATUS_HIDDEN);
	const bool thorn = fighter.IsStatus(STATUS_THORN);
	if (active && slow != state.Slow) SePlayAt(slow ? SE_SLOW_ON : SE_SLOW_OFF, feet, slot);
	if (active && hidden != state.Hidden) SePlayAt(hidden ? SE_HIDE_ON : SE_HIDE_OFF, feet, slot);
	if (active && thorn && !state.Thorn) SePlayAt(SE_THORN, feet, slot);
	state.Slow = slow;
	state.Hidden = hidden;
	state.Thorn = thorn;
	const bool burn = fighter.IsStatus(STATUS_BURN);
	if (burn) m_BurnSe[slot].KeepAt(SE_BURN_LOOP, feet, slot);
	else if (state.Burn) {
		m_BurnSe[slot].Stop();
		if (active) SePlayAt(SE_BURN_OFF, feet, slot);
	}
	state.Burn = burn;

	// % が危ない所を越えた。
	const float percent = fighter.GetPercent();
	if (active && percent >= DANGER_PERCENT && state.Percent < DANGER_PERCENT) SePlayAt(SE_PERCENT_DANGER, feet, slot);
	state.Percent = percent;

	// 足音：地上を走っている間、進んだ距離ごとに鳴らす（ダッシュ・吹っ飛び中は鳴らさない）。
	const float moveX = feet.X - state.Feet.X, moveZ = feet.Z - state.Feet.Z;
	const float move = sqrtf(moveX * moveX + moveZ * moveZ);
	const bool ground = active && state.Active && fighter.IsOnGround() && !fighter.IsDashing()
		&& !fighter.IsLaunched() && !held;
	const bool running = ground && move > STEP_MIN_MOVE && move < STEP_MAX_MOVE;
	if (ground && running != state.Running && move < STEP_MAX_MOVE)
		SePlayAt(running ? SE_MOVE_START : SE_MOVE_BRAKE, feet, slot, -1, 0.46f);
	if (running && state.Running && moveX * state.LastX + moveZ * state.LastZ < -0.002f)
		SePlayAt(SE_MOVE_PIVOT, feet, slot, -1, 0.51f);
	state.LastX = moveX;
	state.LastZ = moveZ;
	state.Running = running;
	if (running) {
		state.StepDistance += move;
		if (state.StepDistance >= STEP_DISTANCE) {
			state.StepDistance -= STEP_DISTANCE;
			// 接地素材を持たない床はマップの代表音を使う。
			static constexpr SE_ID steps[STAGE_MAP_COUNT] = {
				SE_MOVE_STEP_DESK, SE_MOVE_STEP_BLOCK, SE_MOVE_STEP_PLASTIC,
				SE_MOVE_STEP_RUBBER, SE_MOVE_STEP_BOOK, SE_MOVE_STEP_CLOTH
			};
			SePlayAt(steps[stage.GetMap()], feet, slot);
		}
	}
	else if (!fighter.IsOnGround() || !active) state.StepDistance = 0.0f;

	const bool falling = active && state.Active && !held && !fighter.IsOnGround() && feet.Y < state.Feet.Y;
	if (falling) m_Falling[slot].KeepAt(SE_MOVE_DROP, feet, slot, 0.36f);
	else m_Falling[slot].Stop();
	if (falling && fighter.IsLaunched() && !state.Plunging) {
		SePlayAt(SE_MOVE_PLUNGE, feet, slot, -1, 0.42f);
		state.Plunging = true;
	}
	if (!active || fighter.IsOnGround()) state.Plunging = false;

	// 高台を下から通り抜けた（上の面を下から越えた）。
	const STAGE& data = stage.GetStage();
	if (active && state.Active && feet.Y > state.Feet.Y) {
		for (int i = 0; i < data.PlatformCount; ++i) {
			const STAGE_PLATFORM& platform = data.Platforms[i];
			const bool inside = fabsf(feet.X - platform.CenterX) <= platform.HalfWidth && fabsf(feet.Z - platform.CenterZ) <= platform.HalfDepth;
			if (inside && state.Feet.Y < platform.TopY - PLATFORM_PASS_MARGIN && feet.Y >= platform.TopY - PLATFORM_PASS_MARGIN) {
				SePlayAt(SE_MOVE_PLATFORM_PASS, feet, slot);
				break;
			}
		}
	}
	state.Feet = feet;
	state.Active = active;
}

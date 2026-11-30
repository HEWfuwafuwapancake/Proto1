#include "game/battlese.h"
#include "game/armcapsule.h"
#include "game/camera.h"
#include "game/match.h"
#include "game/stage.h"

/*------------------------------------------------------------------------------
	調整用の値
------------------------------------------------------------------------------*/
static constexpr int TIME_WARN_SECONDS = 10; // 残りがこの秒数以下になったら、1秒ごとに警告の音
static constexpr float STEP_DISTANCE = 1.6f; // 地上を走って、この距離ごとに足音を1回（走る速さ 6 で 1秒に約4回）
static constexpr float STEP_MIN_MOVE = 0.01f; // 1フレームにこれより動いていなければ、足音の距離を数えない
static constexpr float STEP_MAX_MOVE = 1.0f; // 1フレームにこれより大きく動いたら（ワープ・復活など）、足音の距離を数えない
static constexpr float DANGER_PERCENT = 150.0f; // % がこれを越えた瞬間に「危ない」の音
static constexpr float PLATFORM_PASS_MARGIN = 0.05f; // 高台の上の面を下から越えたと見る、上の面からの余裕

void BattleSe::Reset()
{
	m_Started = false;
	m_Remaining = -1;
	m_Finished = false;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		m_BurnSe[slot].Stop();
		m_Slots[slot] = {};
	}
	for (bool& active : m_CapsuleActive) active = false;
}

void BattleSe::PlayForListener(int slot, SE_ID id) const
{
	if (SeIsListener(slot)) SePlay(id);
}

void BattleSe::Update(bool inMatch, const FighterManager& fighters, const Camera* cameras, const Match& match,
	const ArmCapsule& capsules, const Stage& stage)
{
	if (!inMatch) {
		// 試合の外では、燃えている音を止め、次に試合へ入ったときに今の状態から数える。
		if (m_Started) Reset();
		return;
	}
	const bool finished = match.GetState() == MATCH_STATE_FINISHED;
	const int remaining = match.GetRemainingSeconds();
	if (!m_Started) {
		// 始めのフレームは、今の状態を覚えるだけにする（得点・ロックオンなどを鳴らさない）。
		m_Started = true;
		if (!finished) {
			SePlay(SE_MATCH_GO);
			SePlay(SE_MATCH_GO_BEEP);
		}
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const Fighter& fighter = fighters.GetFighter(slot);
			const XMFLOAT3 p = fighter.GetPosition();
			SLOT_STATE& state = m_Slots[slot];
			state.Active = fighter.IsActive();
			const bool listener = SeIsListener(slot);
			state.CameraMode = listener ? cameras[slot].GetMode() : -1;
			state.LockTarget = listener ? cameras[slot].GetTarget() : -1;
			state.Stun = fighter.IsStatus(STATUS_STUN);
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
	// 残り時間の警告と時間切れ。
	if (!finished && remaining != m_Remaining && remaining > 0 && remaining <= TIME_WARN_SECONDS) SePlay(SE_MATCH_TIME_WARN);
	if (finished && !m_Finished) SePlay(SE_MATCH_TIME_UP);
	m_Remaining = remaining;
	m_Finished = finished;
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
	if (score > state.Score) PlayForListener(slot, SE_MATCH_SCORE);
	state.Score = score;
	if (state.Active && !active) PlayForListener(slot, SE_MATCH_LOSE);

	// カメラの状態の切り替えと、ロックオン（この PC で遊ぶ人だけ。ほかの人のカメラは動かしていない）。
	const bool listener = SeIsListener(slot);
	const int mode = listener ? camera.GetMode() : -1;
	if (listener && state.CameraMode >= 0 && mode != state.CameraMode) SePlay(SE_CAMERA_MODE);
	state.CameraMode = mode;
	const int target = listener ? camera.GetTarget() : -1;
	if (listener && target != state.LockTarget) {
		if (state.LockTarget < 0) SePlay(SE_LOCK_ON);
		else if (target < 0) SePlay(SE_LOCK_OFF);
		else SePlay(SE_LOCK_CHANGE);
	}
	state.LockTarget = target;

	// つかまれた（つかまれた人に聞こえる）。
	const bool held = fighter.IsHeld();
	if (held && !state.Held) PlayForListener(slot, SE_GRABBED);
	state.Held = held;

	// しびれ・燃える。
	const bool stun = fighter.IsStatus(STATUS_STUN);
	if (stun && !state.Stun) SePlayAt(SE_STUN_ON, feet, slot);
	else if (!stun && state.Stun && active) SePlayAt(SE_STUN_OFF, feet, slot);
	state.Stun = stun;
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
	if (active && state.Active && fighter.IsOnGround() && !fighter.IsDashing() && !fighter.IsLaunched() && !fighter.IsHeld()
		&& move > STEP_MIN_MOVE && move < STEP_MAX_MOVE) {
		state.StepDistance += move;
		if (state.StepDistance >= STEP_DISTANCE) {
			state.StepDistance -= STEP_DISTANCE;
			SePlayAt(SE_MOVE_STEP, feet, slot);
		}
	}
	else if (!fighter.IsOnGround() || !active) state.StepDistance = 0.0f;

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

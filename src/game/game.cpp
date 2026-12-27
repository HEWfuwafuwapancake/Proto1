#include "game/game.h"
#include "physics/podiumcalc.h"
#include "core/shader.h"
#include "core/gametime.h"
#include "input/action.h"
#include "input/keyboard.h"
#include "input/pad.h"
#include "input/mouse.h"
#include "render/backdrop.h"
#include "render/number2d.h"
#include "render/text2d.h"
#include <chrono>
#include <cmath>
#include <fstream>
#include <sstream>

#ifdef _DEBUG
#include "core/debug_ostream.h"
#include "audio/se.h"
#include <iostream>
#endif

// 調整用の値
static constexpr int DEMO_VIEW_FRAMES = 8 * 60; // 見せ場がないときの視点切り替え間隔
static constexpr uint32_t MATCH_SEED_STEP = 0x9e3779b9u;	// やり直すたびに試合の種へ足す値
static constexpr uint32_t MATCH_ROUND_STEP = 0xc2b2ae35u;	// メニューやロビーから始め直すたびに種へ足す値
static constexpr uint32_t CAPSULE_SEED_MASK = 0x85ebca6bu;	// 復活先とは別の乱数列にする
static constexpr int ARM_COST_STEP = 5;	// オプションで耐久の減る量を左右1回で変える量
static constexpr const char* OPTION_SETTINGS_FILE = "settings.ini";	// オプションを保存するファイル（作業フォルダ。Git には送らない）
// オフラインの試し打ち：F5 で相手（ダミー・CPU）の % を切り替え、F6 で相手を 1P の目の前に呼び、F7 で CPU を止める・動かす。
// F8 で当たり判定（攻撃は赤・体は白）を見せる・消す（オフラインだけ。hitboxview.cpp）。
static constexpr float DEBUG_DUMMY_PERCENTS[] = { 100.0f, 150.0f, 50.0f, 0.0f };	// F5 を押すたびにこの順で入れる
static constexpr float DEBUG_DUMMY_FORWARD = 2.5f;	// 呼んだダミーを置く、1P の足元から前への距離
static constexpr float DEBUG_DUMMY_SPACING = 1.5f;	// 呼んだダミーどうしの横の間隔
// Ｇで動いている間も残す入力（メニュー・カメラの操作）。ほかの移動・攻撃などは使わない。
static constexpr uint32_t LIFT_KEPT_BUTTONS = (1u << ACTION_RESTART) | (1u << ACTION_RUMBLE_TOGGLE) | (1u << ACTION_DECIDE)
	| (1u << ACTION_TARGET_LEFT) | (1u << ACTION_TARGET_RIGHT);

bool Game::Initialize(const NET_OPTIONS& options)
{
	m_OfflineSeed = static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
	// 相手への参照は先に渡せるが、Reset の中では初期化済みの相手だけを使う。
	m_Stage.Initialize();
	m_RingOutWall.Initialize();
	m_Participants.Reset();
	for (auto& input : m_Inputs) input = {};
	for (auto& input : m_PreviousInputs) input = {};
	for (auto& input : m_DeviceInputs) input = {};
	m_LobbyCharacters.fill(CHARACTER_DEFAULT);
	m_Fighters.LoadModels();
	m_Effects.Initialize();
	m_Toys.Initialize();
	m_Fighters.Initialize(m_Stage, m_Participants, m_Effects, m_Toys);
	m_HitboxView.Initialize();
	m_Fighters.BindHitboxView(m_HitboxView);
	m_ArmCapsule.Initialize(m_Stage);
	m_StrongestCapsule.Initialize(m_Stage);
	// 腕のモデルは起動時に4枠分だけ読む。参加やTITLE・RETRYでは作り直さない。
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Cameras[i].Initialize(m_Stage, m_Fighters, i, m_Arms[i], m_Match);
		m_Arms[i].Initialize(m_Stage, m_Fighters, i, m_Cameras[i]);
	}
	m_Match.Initialize(m_Fighters, m_Arms);
	m_Gimmick.Initialize(m_Stage, m_Fighters, m_Arms);
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Huds[i].Initialize(m_Cameras[i], m_Fighters, i, m_Match, m_Scene, m_Arms);
		m_Visors[i].Initialize(m_Fighters, i, m_Arms[i], m_Match, m_Scene);
	}
	m_CapsuleGuide.Initialize(m_Stage, m_Fighters, m_Arms, m_Cameras, m_ArmCapsule, m_StrongestCapsule);
	ConfigurePlayers();
	m_CodexMenu.Initialize();
	LoadOptionSettings(); // ホストを開くときに保存した試合の設定を渡すので、通信より先に読む
	const bool connected = m_Net.Initialize(options);
	if (connected && m_Net.IsHost()) m_Net.SetTuning(m_Tuning);
	m_Scene.Start(m_Net.IsOnline());
	ActionSetOnlineEquip(m_Net.IsOnline());
	UpdatePadLights();
#ifdef _DEBUG
	hal::dout << "シーン：タイトル（人 " << m_HumanCount << " 人）" << std::endl;
#endif
	return connected;
}

void Game::Finalize()
{
	m_CodexMenu.Finalize();
	m_Net.Finalize();
	Text2DFinalize();
	m_Match.Finalize();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Arms[i].Finalize();
		m_Cameras[i].Finalize();
	}
	m_CapsuleGuide.Finalize();
	m_ArmCapsule.Finalize();
	m_StrongestCapsule.Finalize();
	m_Fighters.Finalize();
	m_Effects.Finalize();
	m_Toys.Finalize();
	m_RingOutWall.Finalize();
	m_Stage.Finalize();
}

void Game::ConfigurePlayers()
{
	// 前の顔ぶれの保持をすべて離してから、新しい体へ割り当てる。
	for (int i = 0; i < FIGHTER_COUNT; ++i) m_Arms[i].Reset();
	// 人のいない枠のうち CPU にした枠は、CPU の機器番号で体を作る（オンラインはダミーだけ）。
	VersusCalc roster = m_Participants;
	if (!m_Net.IsOnline()) {
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			if (m_Participants.IsCpu(slot)) roster.SetSlotDevice(slot, VERSUS_DEVICE_CPU);
		}
	}
	m_Fighters.Initialize(m_Stage, roster, m_Effects, m_Toys);
	m_HumanCount = 0;
	m_FightingCount = 0;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		Fighter& fighter = m_Fighters.GetFighter(i);
		fighter.SetCharacter(m_LobbyCharacters[i]); // ダミー・CPU もキャラ選択で選んだキャラで描く
		fighter.SetInput(m_Inputs[i], m_PreviousInputs[i]);
		if (fighter.IsHuman()) m_Fighting[m_FightingCount++] = i;
		if (fighter.IsHuman() && !fighter.IsCpu()) m_Humans[m_HumanCount++] = i;
	}
	// 腕とカメラは人と CPU の両方に持たせる。CPU のカメラは画面に出さず、ロックオンの相手を選ぶのに使う。
	for (int k = 0; k < m_FightingCount; ++k) {
		const int slot = m_Fighting[k];
		m_Fighters.BindPlayer(slot, m_Cameras[slot], m_Arms[slot]);
		m_Cameras[slot].SetViewSize((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
		m_Cameras[slot].Reset();
	}
	for (int k = 0; k < m_HumanCount; ++k) {
		const int slot = m_Humans[k];
		m_Huds[slot].SetViewSize(SCREEN_WIDTH, SCREEN_HEIGHT);
		m_Visors[slot].SetViewSize(SCREEN_WIDTH, SCREEN_HEIGHT);
	}
	if (m_HumanCount == 0) {
		// 未参加のタイトルは1つのカメラで初期配置を映す。
		m_Cameras[0].SetViewSize((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
		m_Cameras[0].Reset();
	}
}

void Game::UpdatePadLights() const
{
	for (int pad = 0; pad < PAD_COUNT; ++pad) {
		if (m_Net.IsOnline() && pad != m_Net.GetLocalDevice()) continue;
		XMFLOAT4 color{}; // 未参加は消灯
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			if (m_Participants.GetDevice(slot) == pad) color = Fighter::GetPlayerColor(slot);
		}
		PadSetLightColor(pad, color.x, color.y, color.z);
	}
}

// 試し打ちで動かす相手（ダミーと CPU。人は動かさない。復活待ちは飛ばす）。
static bool IsDebugTarget(const Fighter& fighter)
{
	return (!fighter.IsHuman() || fighter.IsCpu()) && fighter.IsActive();
}

void Game::UpdateDebugDummies()
{
	// 全員の PC で同じ入力にならないので、オンラインでは使わない。
	if (m_Net.IsOnline() || m_HumanCount <= 0) return;
	if (KeyboardIsTrigger(VK_F8)) {
		m_HitboxView.SetVisible(!m_HitboxView.IsVisible());
#ifdef _DEBUG
		hal::dout << (m_HitboxView.IsVisible() ? "試し打ち：当たり判定を見せる" : "試し打ち：当たり判定を消した") << std::endl;
#endif
	}
	if (KeyboardIsTrigger(VK_F7)) {
		m_DebugCpuStopped = !m_DebugCpuStopped;
#ifdef _DEBUG
		hal::dout << (m_DebugCpuStopped ? "試し打ち：CPU を止めた" : "試し打ち：CPU を動かした") << std::endl;
#endif
	}
	const bool setPercent = KeyboardIsTrigger(VK_F5);
	const bool call = KeyboardIsTrigger(VK_F6);
	if (!setPercent && !call) return;
	const Fighter& player = m_Fighters.GetFighter(m_Humans[0]);
	const XMFLOAT3 feet = player.GetPosition();
	const float yaw = player.GetYaw();
	const float forwardX = sinf(yaw), forwardZ = cosf(yaw);
	const float percent = DEBUG_DUMMY_PERCENTS[m_DebugPercentStep];
	if (setPercent) m_DebugPercentStep = (m_DebugPercentStep + 1) % static_cast<int>(sizeof(DEBUG_DUMMY_PERCENTS) / sizeof(DEBUG_DUMMY_PERCENTS[0]));
	int dummyCount = 0;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const Fighter& fighter = m_Fighters.GetFighter(slot);
		if (IsDebugTarget(fighter)) ++dummyCount;
	}
	int index = 0;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		Fighter& dummy = m_Fighters.GetFighter(slot);
		if (!IsDebugTarget(dummy)) continue;
		if (call) {
			// 1P の前に、横一列に並べて 1P の方を向かせる（% は今の値のまま）。
			const float side = (index - (dummyCount - 1) * 0.5f) * DEBUG_DUMMY_SPACING;
			const float keep = dummy.GetPercent();
			dummy.PlaceAt({ feet.x + forwardX * DEBUG_DUMMY_FORWARD + forwardZ * side, feet.y,
				feet.z + forwardZ * DEBUG_DUMMY_FORWARD - forwardX * side }, yaw + XM_PI);
			dummy.SetPercent(keep);
		}
		if (setPercent) dummy.SetPercent(percent);
		++index;
	}
#ifdef _DEBUG
	if (setPercent) hal::dout << "試し打ち：相手を " << percent << "% にした" << std::endl;
	if (call) hal::dout << "試し打ち：相手を 1P の前に呼んだ" << std::endl;
#endif
}

#ifdef _DEBUG
bool Game::StartArmFilm(const std::string& setup, std::string& error)
{
	if (!m_Film.Parse(setup, error)) return false;
	if (m_Net.IsOnline()) { error = "撮影モードはオフラインだけで使えます"; return false; }
	// 同じ手順なら同じ絵になるよう、乱数の種を固定する（ふだんは起動した時刻から作る）。
	static constexpr uint32_t FILM_SEED = 20261213u;
	static constexpr float FILM_AWAY = 26.0f; // 使わないダミーを置く、床の端の近く（カメラに映らない所）
	m_OfflineSeed = FILM_SEED;
	m_Participants.Reset();
	m_LobbyCharacters.fill(CHARACTER_DEFAULT);
	m_Participants.AssignDevice(ACTION_DEVICE_KEYBOARD); // 1P（AI テストの手順のキー・マウスで動かす）
	// ほかの枠は、その場に立つだけのダミーにする（はじめは CPU なので、ダミーになるまで強さを回す）。
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		for (int i = 0; i < VERSUS_CPU_LEVEL_COUNT && m_Participants.IsCpu(slot); ++i) m_Participants.CycleCpu(slot, 1);
	}
	m_Scene.DebugStartMatch(GAME_RULE_DEBUG, STAGE_MAP_ISLAND);
	ConfigurePlayers();
	Restart(false);
	m_Match.SkipCountdown(); // 撮影の手順は、始めてすぐ動ける前提で書いてある
	m_Stage.DebugSetFlatFloor(ArmFilm::FLOOR_HALF_SIZE);

	const ARM_FILM_SETUP& film = m_Film.GetSetup();
	const XMFLOAT3 start = m_Film.GetPlayerStart();
	const float yaw = m_Film.GetPlayerYaw();
	const int player = m_Humans[0];
	m_Fighters.GetFighter(player).PlaceAt({ start.x, start.y, start.z }, yaw);
	bool placedTarget = false;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		if (slot == player) continue;
		Fighter& dummy = m_Fighters.GetFighter(slot);
		if (!placedTarget) {
			const XMFLOAT3 target = m_Film.GetTargetPosition();
			dummy.PlaceAt({ target.x, target.y, target.z }, yaw + XM_PI);
			dummy.SetPercent(film.TargetPercent);
			placedTarget = true;
		}
		else dummy.PlaceAt({ -FILM_AWAY, 0.0f, -FILM_AWAY + slot * 1.5f }, 0.0f);
	}
	const ARM_TYPE left = film.Arm == ARM_TYPE_STRONGEST ? ARM_TYPE_STRONGEST : ARM_TYPE_NONE;
	m_Arms[player].DebugSetTypes(left, film.Arm);
	m_Cameras[player].Reset();
	hal::dout << "撮影：" << ArmGetName(film.Arm) << " を右手に付けて始めた" << std::endl;
	return true;
}
#endif

void Game::Restart(bool retry)
{
	// 試合中に引いた乱数の回数にかかわらず、やり直しでは全員が同じ種を使う。
	const GAME_RULE rule = GetRule();
	if (!retry && !m_Net.IsOnline()) m_OfflineSeed += MATCH_ROUND_STEP;
	m_MatchSeed = retry ? m_MatchSeed + MATCH_SEED_STEP : GetSeed();
	m_Match.SetRule(rule);
	const MATCH_TUNING& tuning = GetTuning();
	// マップはマップ選択で 1P（オンラインはホスト）が選んだもの。もう一度でも同じマップを使う。
	m_Stage.SetMap(m_Scene.GetMap(), TuningCalcValue(tuning, TUNING_MAP_SIZE), TuningCalcValue(tuning, TUNING_RING_OUT));
	m_Fighters.SetMatchSettings(rule, m_MatchSeed, tuning);
	m_ArmCapsule.SetAmount(TuningCalcCapsuleCount(tuning), TuningCalcCapsuleSeconds(tuning));

	// 敵を戻す前に腕を離し、プレイヤー・敵のあとにカメラを戻す。
	for (int k = 0; k < m_FightingCount; ++k) m_Arms[m_Fighting[k]].ResetForMatch(rule, tuning);
	m_Fighters.Reset();
	m_Effects.Reset();
	m_Toys.Reset();
	m_HitboxView.Reset();
	m_Gimmick.Reset();
	if (rule == GAME_RULE_GAME) m_ArmCapsule.Reset(m_MatchSeed ^ CAPSULE_SEED_MASK);
	m_StrongestCapsule.Reset();
	m_CapsuleGuide.Reset();
	for (int k = 0; k < m_FightingCount; ++k) m_Cameras[m_Fighting[k]].Reset();
	for (int k = 0; k < m_FightingCount; ++k) {
		const int slot = m_Fighting[k];
		if (m_Fighters.GetFighter(slot).IsCpu()) m_Cpus[slot].Reset(m_MatchSeed, slot, m_Participants.GetCpuLevel(slot));
	}
	m_Match.Reset(IsDemo());
	m_BattleSe.Reset(); // 次のフレームで環境音を、カウントダウンの合図に合わせて 3・2・1・GO! を鳴らす
	// 腕のチュートリアル映像の、この試合の記録（流した回数・押した記録）を消す。
	for (int k = 0; k < m_HumanCount; ++k) {
		m_Visors[m_Humans[k]].SetTutorialLateLimit(m_TutorialLateLimit);
		m_Visors[m_Humans[k]].ResetTutorial();
	}
#ifdef _DEBUG
	hal::dout << "試合：やり直し" << std::endl;
#endif
}

GAME_RULE Game::GetRule() const
{
	return m_Net.IsOnline() ? m_Net.GetRule() : m_Scene.GetRule();
}

const MATCH_TUNING& Game::GetTuning() const
{
	static const MATCH_TUNING tutorial = TuningCalcDefault();
	if (m_Scene.IsTutorial()) return tutorial;
	return m_Net.IsOnline() ? m_Net.GetTuning() : m_Tuning;
}

bool Game::IsKeyboardInMatch() const
{
	if (m_Scene.GetScene() != SCENE_MATCH) return false;
	// オンラインでも、このPCの人の枠には自分の機器が入っている（ほかのPCの人は VERSUS_DEVICE_REMOTE）。
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const int device = m_Participants.GetDevice(slot);
		if (device == ACTION_DEVICE_KEYBOARD || device == VERSUS_DEVICE_COMBINED) return true;
	}
	return false;
}

bool Game::CanEditTuning() const
{
	return !m_Net.IsOnline() || (m_Net.IsHost() && !m_Net.IsRunning() && m_Scene.GetScene() != SCENE_MATCH);
}

void Game::SetTuning(const MATCH_TUNING& tuning)
{
	if (!CanEditTuning() || !TuningCalcIsValid(tuning)) return;
	if (m_Net.IsOnline()) m_Net.SetTuning(tuning);
	else m_Tuning = tuning;
}

uint32_t Game::GetSeed() const
{
	return m_Net.IsOnline() ? m_Net.GetSeed() + m_Net.GetRound() * MATCH_ROUND_STEP : m_OfflineSeed;
}

void Game::ResetParticipants()
{
	m_Participants.Reset();
	m_LobbyCharacters.fill(CHARACTER_DEFAULT);
	for (auto& value : m_Inputs) value = {};
	for (auto& value : m_PreviousInputs) value = {};
	for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) m_DeviceInputs[device] = ActionGetPlayerInput(device);
	ConfigurePlayers();
	m_Match.Reset();
	UpdatePadLights();
}

void Game::StartTutorial()
{
	m_Participants.Reset();
	m_Participants.AssignDevice(m_MenuDevice);
	m_LobbyCharacters.fill(CHARACTER_DEFAULT);
	ConfigurePlayers();
	Restart(false);
	m_ArmCapsule.ResetTutorial();
	const float y = m_Stage.GetStage().TopY;
	m_Fighters.GetFighter(0).PlaceAt({ 0, y, -6 }, 0);
	m_Fighters.GetFighter(0).SetSpawn({ 0, y, -6 }, 0);
	for (int slot = 1; slot < FIGHTER_COUNT; ++slot) {
		m_Fighters.GetFighter(slot).PlaceAt({ (slot - 2) * 3.0f, y, 7 }, XM_PI);
	}
	m_Cameras[0].Reset();
	m_Match.StartTutorial();
	m_TutorialClipTime = 0;
	m_TutorialFinishTime = 0;
	m_TutorialArm = ARM_TYPE_NONE;
	m_TutorialMoves = 0;
	for (auto& hud : m_Huds) hud.Reset();
	for (auto& visor : m_Visors) visor.Reset();
	UpdatePadLights();
}

void Game::UpdateTutorial()
{
	m_TutorialMoves |= m_Fighters.GetFighter(0).GetMoveEvents();
	const int picked = m_ArmCapsule.UpdateTutorial(m_Fighters, m_Arms[0]);
	if (picked >= 0) {
		m_TutorialArm = static_cast<ARM_TYPE>(picked);
		m_TutorialClipTime = 0;
	}
	else m_TutorialClipTime += GameTimeGetDeltaTime();
	for (int slot = 1; slot < FIGHTER_COUNT; ++slot) {
		auto& dummy = m_Fighters.GetFighter(slot);
		const auto p = dummy.GetPosition();
		const bool outsidePracticeArea = p.x * p.x + (p.z - 7) * (p.z - 7) > 100.0f;
		if (dummy.DidRespawn() || (dummy.IsActive() && outsidePracticeArea && dummy.IsOnGround() && !dummy.IsHeld() && !dummy.IsLaunched()))
			dummy.PlaceAt({ (slot - 2) * 3.0f, m_Stage.GetStage().TopY, 7 }, XM_PI);
	}
}

void Game::DrawTutorial() const
{
	const bool keyboard = m_MenuDevice == ACTION_DEVICE_KEYBOARD || m_MenuDevice == VERSUS_DEVICE_COMBINED;
	const int elapsed = 60 - m_Match.GetRemainingSeconds();
	const XMFLOAT4 white{ 1, 1, 1, 1 }, lime{ 0.78f, 1, 0.2f, 1 };
	const auto word = [&](const char* text, float x, float y, float size, const XMFLOAT4& color) {
		Text2DDraw(Text2DCreate(text, TEXT2D_FONT_BOLD), x, y, size, GLYPH_ALIGN_CENTER, color);
	};
	const char* title = "";
	const char* line = "";
	if (m_Match.GetState() == MATCH_STATE_FINISHED) {
		title = "チュートリアル完了！";
		line = "次は対戦で試してみよう";
	}
	else if (elapsed < 8) {
		title = "1  移動・視点";
		line = keyboard ? "W A S D  移動     マウス / 矢印キー  視点" : "左スティック  移動     右スティック  視点";
	}
	else if (elapsed < 18) {
		const bool jumped = (m_TutorialMoves & FIGHTER_MOVE_AIR_JUMP) != 0;
		const bool dashed = (m_TutorialMoves & (FIGHTER_MOVE_DASH | FIGHTER_MOVE_AIR_DASH)) != 0;
		title = jumped && dashed ? "ジャンプ・ダッシュ成功！" : jumped ? "ダブルジャンプ成功！ ダッシュしよう" : "2  ダブルジャンプ・ダッシュ";
		line = keyboard ? "Space → 空中で Space     C  ダッシュ" : "× → 空中で ×     ○  ダッシュ";
	}
	else if (elapsed < 28) {
		title = "3  腕を拾ってダミーに攻撃";
		line = keyboard ? "J / K（クリック）  単押し・長押しして離す" : "L1 / R1  単押し・長押しして離す";
	}
	else {
		title = "4  好きな腕を試そう！";
		line = "カプセルに触れると装備・交換  ダミーに攻撃";
	}
	Number2DDrawBox({ 300, 86, 680, 86 }, { 0.08f, 0.055f, 0.16f, 0.93f });
	Number2DDrawBox({ 300, 86, 680, 4 }, lime);
	word(title, 640, 98, 26, lime);
	word(line, 640, 135, 20, white);
	if (elapsed < 8) {
		Number2DDrawBox({ 34, 180, 190, 150 }, { 0.08f, 0.055f, 0.16f, 0.92f });
		word("移動 / 視点", 129, 188, 20, white);
		const float angle = GameTimeGetElapsed() * 2.0f;
		Number2DDrawBox({ 118 + cosf(angle) * 43, 250 + sinf(angle) * 32, 22, 22 }, lime);
		word("↑", 129, 215, 20, white);
		word("←       →", 129, 249, 20, white);
		word("↓", 129, 286, 20, white);
	}
	// 空中で2回目のジャンプをすると、さらに上に跳ぶ様子を動く絵で示す。
	if (elapsed >= 8 && elapsed < 18) {
		const float phase = fmodf(GameTimeGetElapsed(), 2.8f);
		const float rise = phase < 0.6f ? phase / 0.6f * 30.0f : phase < 1.2f ? 30.0f + (phase - 0.6f) / 0.6f * 35.0f : (2.8f - phase) / 1.6f * 65.0f;
		Number2DDrawBox({ 34, 180, 190, 210 }, { 0.08f, 0.055f, 0.16f, 0.92f });
		word("ダブルジャンプ", 129, 187, 18, white);
		Number2DDrawBox({ 48, 282, 162, 4 }, white);
		Number2DDrawBox({ 69 + phase * 34, 255 - rise, 22, 22 }, lime);
		word("↑  ↑", 129, 219, 22, white);
		word("ダッシュ", 129, 301, 18, white);
		Number2DDrawBox({ 48, 370, 162, 4 }, white);
		Number2DDrawBox({ 54 + fmodf(phase * 3, 1.0f) * 130, 344, 22, 22 }, lime);
		word("→ → →", 129, 330, 17, white);
	}
	if (m_TutorialArm != ARM_TYPE_NONE && m_TutorialClipTime < 8.0f && m_Match.IsPlaying())
		m_Visors[0].DrawPracticeClip(m_TutorialArm, m_TutorialClipTime, keyboard);
}

bool Game::IsLobbyBack() const
{
	for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
		if (ActionGetMenuInput(device).Back) return true;
	}
	return false;
}

void Game::UpdateMenu()
{
	const SCENE oldScene = m_Scene.GetScene();
	SCENE_INPUT input{};
	for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
		const ACTION_MENU_INPUT menu = ActionGetMenuInput(device);
		// メニューからロビーへ入った決定を、参加の再入力として使わない。
		m_DeviceInputs[device] = ActionGetPlayerInput(device);
		if (menu.Decide && !input.Decide) { input.Decide = true; m_MenuDevice = device; }
		if (fabsf(menu.MoveY) > fabsf(input.MoveY)) input.MoveY = menu.MoveY;
		if (input.CharacterDirection == 0) input.CharacterDirection = menu.CharacterDirection;
		if (oldScene == SCENE_JOIN_ADDRESS) {
			if (device == ACTION_DEVICE_KEYBOARD) m_JoinAddress.Move(menu.Horizontal);
			else if (fabsf(menu.MoveX) > fabsf(input.MoveX)) input.MoveX = menu.MoveX;
			m_JoinAddress.Adjust(menu.Vertical);
			for (char c : menu.Text) {
				if (c >= '0' && c <= '9') m_JoinAddress.AppendDigit(c - '0');
				else if (c == '.') m_JoinAddress.Move(1);
				else if (c == '\b' && !m_JoinAddress.Erase()) input.Back = true;
			}
			// キーボードの Backspace は上で削除。パッドの×はいつでも戻る。
			if (device != ACTION_DEVICE_KEYBOARD) input.Back = input.Back || menu.Back;
		}
		else input.Back = input.Back || menu.Back;
	}
	if (oldScene == SCENE_JOIN_ADDRESS && m_AddressRepeat.Step(input.MoveX, 0, 0.5f)) {
		m_JoinAddress.Move(input.MoveX > 0 ? 1 : -1);
	}
	input.AddressValid = m_JoinAddress.IsValid();
	const SCENE_EVENT event = m_Scene.Step(input, false);
	if (event == SCENE_EVENT_START_TUTORIAL) {
		StartTutorial();
		return;
	}
	if (event == SCENE_EVENT_TUNING_RESET) {
		m_TuningResetSe = true;
		SetTuning(TuningCalcDefault());
		m_ArmCosts = ArmCostCalcDefault();
		ActionSetLookSensitivityLevel(ActionGetLookSensitivityDefaultLevel());
		m_ControlGuide = CONTROL_GUIDE_OFF;
		m_TutorialLateLimit = ArmTutorialRule::LATE_LIMIT_DEFAULT;
		SetCalmEffects(false);
		for (int i = 0; i < SE_VOLUME_COUNT; ++i) SeSetVolumeLevel(static_cast<SE_VOLUME>(i), SeGetVolumeDefaultLevel());
	}
	else if (event == SCENE_EVENT_OPTIONS_SAVE) {
		// 書けなかったときは保存済みにしない（「未保存の変更あり」のまま残る）。
		const OPTION_SETTINGS settings = GetOptionSettings();
		if (WriteOptionSettings(settings)) {
			m_SavedSettings = settings;
			m_OptionsSaveSe = true;
		}
	}
	else if (event == SCENE_EVENT_SOUND_VOLUME_CHANGE) {
		// サウンドの画面の行は SE_VOLUME と同じ並び。
		static_assert(SOUND_ITEM_BACK == static_cast<int>(SE_VOLUME_COUNT), "SOUND_ITEM の音量の行と SE_VOLUME をそろえる");
		const auto volume = static_cast<SE_VOLUME>(m_Scene.GetCursor());
		SeSetVolumeLevel(volume, SeGetVolumeLevel(volume) + input.CharacterDirection);
	}
	else if (event == SCENE_EVENT_LOOK_SENSITIVITY_CHANGE) {
		ActionSetLookSensitivityLevel(ActionGetLookSensitivityLevel() + input.CharacterDirection);
	}
	else if (event == SCENE_EVENT_CONTROL_GUIDE_CHANGE) {
		// オフ・キーボード・パッドを左右で回す（端で止めずに一周する）。
		m_ControlGuide = static_cast<CONTROL_GUIDE>((m_ControlGuide + input.CharacterDirection + CONTROL_GUIDE_COUNT) % CONTROL_GUIDE_COUNT);
	}
	else if (event == SCENE_EVENT_CALM_CHANGE) {
		SetCalmEffects(!m_CalmEffects);
	}
	else if (event == SCENE_EVENT_TUTORIAL_LIMIT_CHANGE) {
		// 0〜上限の回数で、端では止める。
		const int limit = m_TutorialLateLimit + input.CharacterDirection;
		m_TutorialLateLimit = limit < 0 ? 0 : (limit > ArmTutorialRule::LATE_LIMIT_MAX ? ArmTutorialRule::LATE_LIMIT_MAX : limit);
	}
	else if (event == SCENE_EVENT_ARM_COST_CHANGE) {
		// オプションはオフラインのメニューからしか開かないので、表はいつでも書き換えてよい。
		int row = 0, item = 0;
		if (ArmCostCalcUsedCell(m_Scene.GetCursor(), row, item)) {
			ArmCostCalcSet(m_ArmCosts, row, item, m_ArmCosts.Values[row][item] + input.CharacterDirection * ARM_COST_STEP);
		}
	}
	else if (event == SCENE_EVENT_TUNING_CHANGE) {
		MATCH_TUNING tuning = GetTuning();
		const auto item = static_cast<TUNING_ITEM>(m_Scene.GetCursor());
		const int next = tuning.Levels[item] + input.CharacterDirection;
		if (next >= 0 && next < TuningCalcLevelCount(item)) {
			tuning.Levels[item] = static_cast<uint8_t>(next);
			SetTuning(tuning);
		}
	}
	if (oldScene != SCENE_JOIN_ADDRESS && m_Scene.GetScene() == SCENE_JOIN_ADDRESS) {
		const std::string addresses = NetSocket::GetLocalAddresses();
		m_AddressRepeat.Reset(false);
		m_JoinAddress.Initialize(addresses.substr(0, addresses.find(" / ")));
	}
	if (event == SCENE_EVENT_HOST || event == SCENE_EVENT_JOIN) {
		NET_OPTIONS options;
		options.Mode = event == SCENE_EVENT_HOST ? NET_MODE_HOST : NET_MODE_JOIN;
		options.Host = m_JoinAddress.GetText();
		options.Delay = LOCKSTEP_AUTO_DELAY;
		// キャラはロビー（キャラ選択）で選ぶので、はじめのキャラで接続する。
		if (m_Net.Initialize(options, CHARACTER_DEFAULT, m_Scene.GetRule())) {
			if (m_Net.IsHost()) m_Net.SetTuning(m_Tuning);
			m_Scene.OpenLobby();
		}
		else m_Scene.ShowModes(); // 理由は NetSession がタイトルバーへ残す。
		ActionSetOnlineEquip(m_Net.IsOnline());
		// オフラインで替えた装備が残ると、相手の画面と腕がずれて DESYNC になる。
		for (int i = 0; i < FIGHTER_COUNT; ++i) m_Arms[i].ResetEquip();
		ResetParticipants();
	}
	else if (oldScene == SCENE_MODE_SELECT && m_Scene.GetScene() == SCENE_TITLE) {
		// 対戦方法を決めた機器を 1P にしてキャラ選択へ入る（準備OKはまだ）。
		m_Participants.Reset();
		m_LobbyCharacters.fill(CHARACTER_DEFAULT);
		m_Participants.AssignDevice(m_MenuDevice);
		UpdatePadLights();
	}
}

void Game::Update()
{
	// メニューの効果音は、更新の前と後で変わったことから選ぶ（途中で return するところがあるので、ここでまとめて見る）。
	const MENU_SE_STATE before = GetMenuSeState();
	bool back = false;
	bool decide = false;
	bool side = false;
	for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
		if (m_Net.IsOnline() && m_Net.GetLocalDevice() >= 0 && device != m_Net.GetLocalDevice()) continue;
		const ACTION_MENU_INPUT menu = ActionGetMenuInput(device);
		back = back || menu.Back;
		decide = decide || menu.Decide;
		side = side || menu.CharacterDirection != 0;
	}
	m_TuningResetSe = false;
	m_OptionsSaveSe = false;
	UpdateSeListeners();
	UpdateFrame();
	m_MenuSe.Update(before, GetMenuSeState(), back, decide, side, m_TuningResetSe, m_OptionsSaveSe);
	const SCENE scene = m_Scene.GetScene();
	SeUpdateTitle(scene == SCENE_GAME_START);
#ifdef _DEBUG
	if (scene == SCENE_SOUND) {
		if (KeyboardIsTrigger(VK_PRIOR)) SePreview(KeyboardWasShiftDown(VK_PRIOR) ? -10 : -1);
		else if (KeyboardIsTrigger(VK_NEXT)) SePreview(KeyboardWasShiftDown(VK_NEXT) ? 10 : 1);
		else if (KeyboardIsTrigger(VK_HOME)) SePreview(0);
		else if (KeyboardIsTrigger(VK_END)) SeStopPreview();
	}
	else if (before.Scene == SCENE_SOUND) SeStopPreview();
#endif
	m_BattleSe.Update(scene == SCENE_MATCH || scene == SCENE_PAUSE, m_Fighters, m_Cameras, m_Match, m_ArmCapsule, m_Stage, m_StrongestCapsule, m_Arms);
}

void Game::UpdateSeListeners() const
{
	// 戦闘の音を聞く人（この PC で遊ぶ人）。デモ中は映している CPU、それ以外は自分だけ。
	// 位置とカメラは前のフレームのもの（1フレーム遅れても聞こえ方は変わらない）。
	const SCENE scene = m_Scene.GetScene();
	if (scene != SCENE_MATCH && scene != SCENE_PAUSE) {
		SeSetListeners(nullptr, 0);
		return;
	}
	SE_LISTENER listeners[SE_LISTENER_MAX];
	int count = 0;
	const int views = IsDemo() ? 1 : m_HumanCount;
	for (int k = 0; k < views && count < SE_LISTENER_MAX; ++k) {
		const int slot = IsDemo() ? m_DemoSlot : m_Humans[k];
		if (m_Net.IsOnline() && slot != m_Net.GetLocalSlot()) continue;
		const XMFLOAT3 p = m_Fighters.GetFighter(slot).GetPosition();
		const XMFLOAT3 forward = m_Cameras[slot].GetDirection();
		SE_LISTENER& listener = listeners[count++];
		listener.Position = { p.x, p.y, p.z };
		listener.Right = { forward.z, 0.0f, -forward.x }; // 上向きと正面の外積（左手系）
		listener.Slot = slot;
	}
	// 同じ距離なら枠の小さい人を選ぶので、スロットの順に並べる。
	for (int i = 1; i < count; ++i) {
		for (int j = i; j > 0 && listeners[j - 1].Slot > listeners[j].Slot; --j) {
			const SE_LISTENER swap = listeners[j];
			listeners[j] = listeners[j - 1];
			listeners[j - 1] = swap;
		}
	}
	SeSetListeners(listeners, count);
}

OPTION_SETTINGS Game::GetOptionSettings() const
{
	OPTION_SETTINGS settings;
	settings.Tuning = m_Tuning; // オプションはオフラインのメニューからしか開かないので、この PC の設定を保存する
	settings.ArmCosts = m_ArmCosts;
	settings.LookSensitivityLevel = ActionGetLookSensitivityLevel();
	settings.ControlGuide = m_ControlGuide;
	settings.TutorialLateLimit = m_TutorialLateLimit;
	settings.CalmEffects = m_CalmEffects;
	for (int i = 0; i < SETTINGS_VOLUME_COUNT; ++i) settings.VolumeLevels[i] = SeGetVolumeLevel(static_cast<SE_VOLUME>(i));
	return settings;
}

void Game::LoadOptionSettings()
{
	static_assert(SETTINGS_VOLUME_COUNT == static_cast<int>(SE_VOLUME_COUNT), "保存する音量の数と SE_VOLUME をそろえる");
	OPTION_SETTINGS settings = GetOptionSettings();
	std::ifstream file(OPTION_SETTINGS_FILE, std::ios::binary);
	if (file) {
		std::stringstream text;
		text << file.rdbuf();
		SettingsCalcParse(text.str(), settings);
		if (TuningCalcIsValid(settings.Tuning)) m_Tuning = settings.Tuning;
		m_ArmCosts = settings.ArmCosts;
		ActionSetLookSensitivityLevel(settings.LookSensitivityLevel);
		m_ControlGuide = settings.ControlGuide;
		m_TutorialLateLimit = settings.TutorialLateLimit;
		SetCalmEffects(settings.CalmEffects);
		for (int i = 0; i < SETTINGS_VOLUME_COUNT; ++i) SeSetVolumeLevel(static_cast<SE_VOLUME>(i), settings.VolumeLevels[i]);
	}
	// 範囲にそろえたあとの値を「保存済み」とする（ファイルがなければ、はじめの値が保存済み）。
	m_SavedSettings = GetOptionSettings();
}

void Game::SetCalmEffects(bool calm)
{
	m_CalmEffects = calm;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Cameras[i].SetCalm(calm);
		m_Huds[i].SetCalm(calm);
		m_Visors[i].SetCalm(calm);
	}
	m_CodexMenu.SetCalm(calm);
	m_CapsuleGuide.SetCalm(calm);
}

bool Game::WriteOptionSettings(const OPTION_SETTINGS& settings) const
{
	std::ofstream file(OPTION_SETTINGS_FILE, std::ios::binary | std::ios::trunc);
	if (!file) return false;
	file << SettingsCalcFormat(settings);
	return static_cast<bool>(file);
}

MENU_SE_STATE Game::GetMenuSeState() const
{
	MENU_SE_STATE state;
	state.Scene = m_Scene.GetScene();
	state.Cursor = m_Scene.GetCursor();
	state.Map = static_cast<int>(m_Scene.GetMap());
	state.Rule = static_cast<int>(GetRule());
	state.Focus = m_Participants.GetLobbyFocus();
	// 設定のどれかが変わったと分かればよいので、段と表の値を重みをつけて足す。
	unsigned values = static_cast<unsigned>(ActionGetLookSensitivityLevel());
	values = values * 31u + static_cast<unsigned>(m_ControlGuide);
	values = values * 31u + static_cast<unsigned>(m_TutorialLateLimit);
	values = values * 31u + (m_CalmEffects ? 1u : 0u);
	for (int i = 0; i < SE_VOLUME_COUNT; ++i) values = values * 31u + static_cast<unsigned>(SeGetVolumeLevel(static_cast<SE_VOLUME>(i)));
	for (uint8_t level : GetTuning().Levels) values = values * 31u + level;
	for (const auto& row : m_ArmCosts.Values) {
		for (int value : row) values = values * 31u + static_cast<unsigned>(value);
	}
	state.Values = values;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		state.Characters[slot] = static_cast<int>(m_LobbyCharacters[slot]);
		state.CpuLevels[slot] = m_Participants.GetCpuLevel(slot);
		if (m_Participants.GetDevice(slot) != VERSUS_DEVICE_DUMMY) state.Joined |= 1u << slot;
		if (m_Participants.IsReady(slot)) state.Ready |= 1u << slot;
	}
	if (m_Net.IsOnline()) {
		// オンラインは通信の準備OKを見る。音は自分の準備・取り消しだけで鳴らす（ほかの人の準備では鳴らさない）。
		const int local = m_Net.GetLocalSlot();
		const unsigned mine = local >= 0 && m_Net.IsLocalReady() ? 1u << local : 0u;
		state.Joined = mine;
		state.Ready = mine;
		state.Online = true;
		state.Host = m_Net.IsHost();
		state.NetMask = m_Net.GetMask();
		state.NetLost = m_Net.GetDisconnectedMask();
		state.NetError = !m_Net.GetError().empty();
	}
	if (state.Scene == SCENE_JOIN_ADDRESS) state.Address = m_JoinAddress.GetText();
	return state;
}

// タイトルでは決定以外のキーやマウスボタン、遊びを除いたスティックも操作とする。
// 0xF0 から上は日本語 IME のモード（英数・半角など）を表すキーで、押していなくても押した状態で返るので調べない。
static constexpr int DEMO_INPUT_KEY_END = 0xF0;
static bool HasDemoInput()
{
	for (int key = 1; key < DEMO_INPUT_KEY_END; ++key) {
		if (KeyboardIsPress(key) || KeyboardIsTrigger(key)) return true;
	}
	if (MouseGetDeltaX() || MouseGetDeltaY()) return true;
	for (int pad = 0; pad < PAD_COUNT; ++pad) {
		const auto left = PadGetLeftStick(pad), right = PadGetRightStick(pad);
		if (left.X || left.Y || right.X || right.Y) return true;
		for (unsigned int bit = 1; bit <= PAD_BUTTON_DPAD_LEFT; bit <<= 1) {
			if (PadIsPress(pad, static_cast<PAD_BUTTON>(bit))) return true;
		}
	}
	return false;
}

int Game::GetViewSlot() const
{
	return m_Net.IsOnline() ? m_Net.GetLocalSlot() : (IsDemo() ? m_DemoSlot : 0);
}

void Game::UpdateDemoCamera()
{
	// 撃破した人を映し、最強アームの持ち主がいればそちらを優先する。
	const int count = m_Fighters.GetKoRecordCount();
	if (count > m_DemoKoCount) {
		m_DemoSlot = m_Fighters.GetKoRecord(count - 1).Killer;
		m_DemoViewFrames = 0;
	}
	m_DemoKoCount = count;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (m_Fighters.GetFighter(i).IsActive() && m_Arms[i].IsUnbreakable(0)) {
			m_DemoSlot = i;
			m_DemoViewFrames = 0;
			return;
		}
	}
	if (++m_DemoViewFrames < DEMO_VIEW_FRAMES && m_Fighters.GetFighter(m_DemoSlot).IsActive()) return;
	for (int i = 1; i <= FIGHTER_COUNT; ++i) {
		const int next = (m_DemoSlot + i) % FIGHTER_COUNT;
		if (!m_Fighters.GetFighter(next).IsActive()) continue;
		m_DemoSlot = next;
		m_DemoViewFrames = 0;
		break;
	}
}

void Game::UpdateFrame()
{
	// オンラインは全員が同じ減り方になるよう、はじめの表を使う。
	const ARM_COST_TABLE costs = m_Net.IsOnline() ? ArmCostCalcDefault() : m_ArmCosts;
	for (auto& arms : m_Arms) arms.SetCosts(costs);
	// 前のフレームで変わった画面・カーソルを覚え、選んだボタンを弾ませる（1フレーム遅れても見た目は変わらない）。
	m_CodexMenu.Update(m_Scene);
	const SCENE oldScene = m_Scene.GetScene();
	const bool checkInput = oldScene == SCENE_GAME_START || IsDemo();
	if (m_Scene.StepDemo(checkInput && HasDemoInput(), m_Match.GetState() == MATCH_STATE_FINISHED)) {
		ResetParticipants();
		for (int i = 0; i < FIGHTER_COUNT; ++i) {
			m_Huds[i].Reset();
			m_Visors[i].Reset();
		}
		if (IsDemo()) {
			// 初期状態の空き枠はすべて CPU。プレイヤー用の機器は割り当てない。
			for (int i = 0; i < FIGHTER_COUNT; ++i) {
				m_Fighters.GetFighter(i).SetCharacter(static_cast<CHARACTER_TYPE>(i % CHARACTER_COUNT));
			}
			m_DemoSlot = m_DemoKoCount = m_DemoViewFrames = 0;
			Restart(false);
		}
		return; // デモを止めた入力ではタイトルを決定しない
	}
	if (oldScene == SCENE_GAME_START || oldScene == SCENE_MODE_SELECT || oldScene == SCENE_JOIN_ADDRESS || oldScene == SCENE_OPTIONS || oldScene == SCENE_ARM_COSTS
		|| oldScene == SCENE_SOUND) {
		UpdateMenu();
		return;
	}
	// オンラインのキャラ選択：準備OKなら、選んだ機器の戻るで準備OKだけを取り消してロビーに残る（接続と仲間はそのまま）。
	// 準備OKでなければ、戻るで接続を閉じて前の画面へ。オフラインの戻るは、機器ごとに下で扱う。
	if (oldScene == SCENE_TITLE && m_Net.IsOnline() && m_Net.IsLocalReady()) {
		const int device = m_Net.GetLocalDevice();
		if (device >= 0 && ActionGetMenuInput(device).Back) m_Net.CancelReady();
	}
	else if (oldScene == SCENE_TITLE && m_Net.IsOnline() && IsLobbyBack()) {
		m_Scene.Step({ false, false, 0.0f, true }, false);
		m_Net.Finalize();
		ActionSetOnlineEquip(false);
		ResetParticipants();
		return;
	}
	bool start = false;
	// オンラインでは TakeFrame が成功したときだけ初登場を進める。
	const auto intro = [&]() {
		return oldScene == SCENE_MATCH && !m_Scene.IsTutorial() && GetRule() == GAME_RULE_GAME && m_Match.IsPlaying()
			&& m_StrongestCapsule.StepIntro(m_Match.GetRemainingSeconds());
	};
	int32_t onlineFrame = -1;
	if (m_Net.IsOnline()) {
		m_Net.Update(); // 入力待ちでも受信・再送・機器選択を続ける。
		if (!m_Net.IsOnline()) {
			// ホスト切断・参加拒否では、リモート枠と前入力を捨ててモード選択へ戻す。
			ActionSetOnlineEquip(false);
			m_Scene.ShowModes();
			ResetParticipants();
			return;
		}
		if (oldScene == SCENE_TITLE) {
			for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
				int device = VERSUS_DEVICE_DUMMY;
				if (m_Net.GetReadyMask() & (1u << slot)) {
					device = slot == m_Net.GetLocalSlot() ? m_Net.GetLocalDevice() : VERSUS_DEVICE_REMOTE;
				}
				m_Participants.SetSlotDevice(slot, device);
				m_LobbyCharacters[slot] = m_Net.GetCharacter(slot);
			}
		}
		if (oldScene == SCENE_TITLE) {
			// 機器を選ぶ前は入力のあった機器、選んだあとはその機器で操作する。
			ACTION_MENU_INPUT menu{};
			for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
				if (m_Net.GetLocalDevice() >= 0 && m_Net.GetLocalDevice() != device) continue;
				const ACTION_MENU_INPUT candidate = ActionGetMenuInput(device);
				if (candidate.MoveX != 0.0f || candidate.MoveY != 0.0f || candidate.CharacterDirection != 0) { menu = candidate; break; }
			}
			// ホストは左スティックの上下でルールの行と自分のカードを行き来し、ルールの行では十字キーの左右でルールを変える。
			if (m_Net.IsHost()) m_Participants.MoveLobbyFocus(menu.MoveX, menu.MoveY, false);
			if (m_Net.IsHost() && m_Participants.GetLobbyFocus() == VERSUS_LOBBY_FOCUS_RULE) m_Net.CycleRule(menu.CharacterDirection);
			else m_Net.CycleLocalCharacter(menu.CharacterDirection);
		}
		UpdatePadLights();
		LOCKSTEP_FRAME frame;
		if (!m_Net.TakeFrame(frame)) return; // ゲームの計算・前入力・カメラは進めない。
		onlineFrame = frame.Number;
		if (intro()) {
			FinishFrame(onlineFrame);
			return;
		}
		start = oldScene == SCENE_TITLE;
		if (start) {
			for (auto& value : m_Inputs) value = {};
		}
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			m_PreviousInputs[slot] = m_Inputs[slot];
			m_Inputs[slot] = frame.Inputs[slot];
			m_Fighters.GetFighter(slot).SetInput(m_Inputs[slot], m_PreviousInputs[slot]);
		}
	}
	else {
		if (intro()) return;
		// ひとりで遊ぶ：選んだ機器の決定で準備OK → 開始。戻るで取り消す。
		// 1P は左スティック（上でルールの行、左右で横に並んだカード）で選び、十字キーでルール・ダミーや CPU のキャラと強さも変える。
		bool back = false;
		for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
			const PLAYER_INPUT current = ActionGetPlayerInput(device);
			if (oldScene == SCENE_TITLE) {
				const ACTION_MENU_INPUT menu = ActionGetMenuInput(device);
				const bool decide = ActionCalcPlayerTrigger(current, m_DeviceInputs[device], ACTION_DECIDE);
				const int slot = m_Participants.FindSlot(device);
				int focus = slot; // 1P 以外は自分のカードだけを操作する
				if (slot == 0) {
					m_Participants.MoveLobbyFocus(menu.MoveX, menu.MoveY, true);
					focus = m_Participants.GetLobbyFocus();
				}
				if (focus == VERSUS_LOBBY_FOCUS_RULE) m_Scene.CycleRule(menu.CharacterDirection);
				else if (focus > 0 && focus != slot) {
					// 1P が人のいない枠を選んでいる：十字キーの左右でキャラ、上下でダミー ⇔ CPU よわい ⇔ ふつう ⇔ つよい を切り替える。
					// キーボードには十字キーの上下がないので、決定（Enter）でも強いほうへ回す。
					m_LobbyCharacters[focus] = SceneCalc::CycleCharacter(m_LobbyCharacters[focus], menu.CharacterDirection);
					if (menu.Vertical != 0) m_Participants.CycleCpu(focus, menu.Vertical);
					else if (decide) m_Participants.CycleCpu(focus, 1);
				}
				else if (slot >= 0 && !m_Participants.IsReady(slot)) {
					// 準備OKにした人は、取り消すまでキャラを変えない。
					m_LobbyCharacters[slot] = SceneCalc::CycleCharacter(m_LobbyCharacters[slot], menu.CharacterDirection);
				}
				if (decide && slot == 0 && focus == slot) {
					if (m_Participants.LobbyDecide(device) == VERSUS_LOBBY_DECIDE_START) start = true;
				}
				else if (!decide && menu.Back && m_Participants.LobbyCancel(device) == VERSUS_LOBBY_CANCEL_BACK) back = true;
			}
			m_DeviceInputs[device] = current;
		}
		if (back && !start) {
			m_Scene.Step({ false, false, 0.0f, true }, false);
			ResetParticipants();
			return;
		}
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			m_PreviousInputs[slot] = m_Inputs[slot];
			const int device = m_Participants.GetDevice(slot);
			m_Inputs[slot] = device >= 0 && device < ACTION_DEVICE_COUNT ? m_DeviceInputs[device] : ActionGetPlayerInput(device);
			// F1〜F4は機器ではなく人のスロットを選ぶ。パッドの人にも従来どおり配る。
			m_Inputs[slot].Equip = m_Participants.IsHuman(slot) ? ActionGetEquipKey(slot) : ACTION_EQUIP_KEY{ -1, -1 };
			if (m_Fighters.GetFighter(slot).IsCpu()) {
				// CPU は試合中だけ、前のフレームの状況から人と同じ形の入力を作る。
				m_Inputs[slot] = oldScene == SCENE_MATCH && m_Match.IsPlaying() && (IsDemo() || !m_DebugCpuStopped)
					? m_Cpus[slot].Update(m_Stage, m_Fighters, m_Arms[slot], m_Cameras[slot], m_ArmCapsule, GetRule(),
						IsDemo() && m_StrongestCapsule.IsActive() ? &m_StrongestCapsule.GetPosition() : nullptr) : PLAYER_INPUT{};
			}
			m_Fighters.GetFighter(slot).SetInput(m_Inputs[slot], m_PreviousInputs[slot]);
		}
	}
	SCENE_INPUT input{ ActionCalcPlayerTrigger(m_Inputs[0], m_PreviousInputs[0], ACTION_DECIDE),
		ActionCalcPlayerTrigger(m_Inputs[0], m_PreviousInputs[0], ACTION_RESTART), ActionCalcPlayerMove(m_Inputs[0]).Y };
	if (IsDemo()) input = {};
	if (oldScene == SCENE_TITLE) input = { start, false, 0.0f };
	if (oldScene == SCENE_MAP_SELECT) {
		// マップは 1P（オンラインはホスト）が、全員の PC に届いた 1P の入力で選ぶ（オンラインでも全員同じに進む）。
		input.Restart = false;
		input.MoveX = ActionCalcPlayerMove(m_Inputs[0]).X;
		// キャラ選択の開始に押した決定は、1P の入力に1フレーム遅れて届くことがある。一度離すまでマップを決めない。
		if (m_MapDecideHeld) {
			if (!ActionCalcPlayerPress(m_Inputs[0], ACTION_DECIDE)) m_MapDecideHeld = false;
			input.Decide = false;
		}
		// 戻る（キャラ選択へ）はオフラインだけ。1P の機器の Backspace / ×。
		if (!m_Net.IsOnline()) input.Back = ActionGetMenuInput(m_Participants.GetDevice(0)).Back;
	}
	if (!m_Net.IsOnline() && (oldScene == SCENE_MATCH || oldScene == SCENE_PAUSE)) {
		// オフラインの OPTIONS（キーボードは R）は、試合を止めるメニューを開く・閉じる。参加しているだれが押してもよい。
		// やり直しは時間切れのあとだけ（オンラインは全員の入力をそろえる必要があるので、今までどおり 1P のやり直し）。
		bool pause = false;
		for (int k = 0; k < m_HumanCount; ++k) {
			const int slot = m_Humans[k];
			if (ActionCalcPlayerTrigger(m_Inputs[slot], m_PreviousInputs[slot], ACTION_RESTART)) pause = true;
		}
		const bool finished = m_Match.GetState() == MATCH_STATE_FINISHED;
		input.Restart = input.Restart && finished;
		input.Pause = pause;
		if (oldScene == SCENE_PAUSE) {
			// メニューの中は、どの機器の上下・決定・戻るでも動かせる。
			input.Decide = false;
			input.MoveY = 0.0f;
			for (int device = 0; device < ACTION_DEVICE_COUNT; ++device) {
				const ACTION_MENU_INPUT menu = ActionGetMenuInput(device);
				if (menu.Decide) input.Decide = true;
				if (menu.Back) input.Back = true;
				if (fabsf(menu.MoveY) > fabsf(input.MoveY)) input.MoveY = menu.MoveY;
			}
		}
	}
	if (oldScene == SCENE_MATCH) {
		// 全員の体・体当たり → カプセル → カメラ → キャラの向き → 腕の順を保つ。
		m_Stage.Update();
		if (m_Match.IsPlaying()) {
			// Ｇで動いている人（今受け付けた人を含む）は、このフレームの移動・ジャンプ・攻撃などの入力を使わない。
			// Ｇに使った触手のボタンは、離すまで腕に渡さない（着地したあとに触手が出ないように）。
			const int lifting = m_Gimmick.PreUpdate();
			for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
				const uint32_t held = m_Gimmick.GetHeldButtons(slot);
				if ((lifting & (1 << slot)) == 0 && held == 0) continue;
				m_Inputs[slot].Buttons &= ~held;
				if (lifting & (1 << slot)) {
					m_Inputs[slot].MoveX = 0;
					m_Inputs[slot].MoveY = 0;
					m_Inputs[slot].Buttons &= LIFT_KEPT_BUTTONS;
				}
				m_Fighters.GetFighter(slot).SetInput(m_Inputs[slot], m_PreviousInputs[slot]);
			}
			UpdateDebugDummies();
			m_Fighters.Update();
			m_Gimmick.PostUpdate();
			if (m_Scene.IsTutorial()) {
				if (m_Fighters.GetFighter(0).DidRespawn()) m_Arms[0].ResetForRespawn();
				UpdateTutorial();
			}
			else if (GetRule() == GAME_RULE_GAME) {
				// 復活した地点で拾った腕まで、あとから外さないようにする。
				for (int k = 0; k < m_FightingCount; ++k) {
					const int slot = m_Fighting[k];
					if (m_Fighters.GetFighter(slot).DidRespawn()) m_Arms[slot].ResetForRespawn();
					// やられた（場外で復活待ちになった）人の最強アームは、すぐ外す（カプセルがもう一度出る）。
					if (!m_Fighters.GetFighter(slot).IsActive()) m_Arms[slot].DropStrongest();
				}
				m_ArmCapsule.Update(m_Fighters, m_Arms, m_Match.GetRemainingSeconds());
				m_StrongestCapsule.Update(m_Fighters, m_Arms, m_Match.GetRemainingSeconds());
			}
		}
		for (int k = 0; k < m_FightingCount; ++k) m_Cameras[m_Fighting[k]].Update();
		if (m_Match.IsPlaying()) m_Fighters.UpdateFacing();
		// DEBUG の装備切り替えは時間切れのあとも受け付ける。
		for (int k = 0; k < m_FightingCount; ++k) m_Arms[m_Fighting[k]].Update(m_Match.IsPlaying());
		// 当てた人・当てられた人の画面だけを揺らす（描画だけ）。
		for (int k = 0; k < m_FightingCount; ++k) {
			const int slot = m_Fighting[k];
			m_Cameras[slot].AddShake(m_Fighters.TakeShake(slot));
			m_Huds[slot].AddScreenFlash(m_Fighters.TakeScreenFlash(slot));
		}
		m_HitboxView.Update();
		m_Fighters.FlushDamageEffects();
		m_Effects.Update();
		m_Toys.Update(m_Fighters);
		// 開始のカウントダウン中は、体を動かさずに立ちのアニメだけ進める。
		if (m_Match.GetState() != MATCH_STATE_FINISHED) m_Fighters.UpdateAnimation();
	}
	const bool finished = m_Match.GetState() == MATCH_STATE_FINISHED;
	if (m_Scene.IsTutorial() && finished) m_TutorialFinishTime += GameTimeGetDeltaTime();
	if (m_Scene.IsTutorial() && finished) input = {};
	const SCENE_EVENT event = m_Scene.Step(input, finished && (!m_Scene.IsTutorial() || m_TutorialFinishTime >= 2.0f));
	if (event == SCENE_EVENT_BACK_MENU && oldScene != SCENE_TITLE) {
		ResetParticipants();
		return;
	}
	if (m_Scene.GetScene() == SCENE_RESULT && m_Scene.GetPodiumFrame() <= PodiumCalc::FRAMES) m_CodexMenu.UpdatePodium(m_Scene, m_Fighters.GetVersus(), m_LobbyCharacters, m_Arms);
	if (event == SCENE_EVENT_OPEN_MAP_SELECT) {
		// キャラ選択で決まった参加者で体を作り、選んでいるマップを背景に映す。
		ConfigurePlayers();
		m_MapDecideHeld = true;
		m_Stage.SetMap(m_Scene.GetMap(), TuningCalcValue(GetTuning(), TUNING_MAP_SIZE), TuningCalcValue(GetTuning(), TUNING_RING_OUT));
	}
	else if (event == SCENE_EVENT_START_MATCH) {
		// マップ選択から始めるときは新しい試合、試合中・結果からはもう一度（同じ種の続き）。
		Restart(oldScene != SCENE_MAP_SELECT);
	}
	else if (event == SCENE_EVENT_BACK_LOBBY) {
		// 参加者とキャラはそのまま、準備OKだけ消してキャラ選択へ戻る。
		if (m_Net.IsOnline()) m_Net.ReturnToLobby();
		else m_Participants.ClearReady();
		ConfigurePlayers();
		m_Match.Reset();
	}
	else if (event == SCENE_EVENT_BACK_TITLE) {
		if (m_Net.IsOnline()) {
			m_Net.ReturnToLobby();
			ConfigurePlayers();
			m_Match.Reset();
		}
		else ResetParticipants();
	}
	else if (oldScene == SCENE_MATCH) m_Match.Update();
	// マップ選択では、選んでいるマップを背景のぼかした3Dに映す。
	if (m_Scene.GetScene() == SCENE_MAP_SELECT && m_Stage.GetMap() != m_Scene.GetMap()) {
		m_Stage.SetMap(m_Scene.GetMap(), TuningCalcValue(GetTuning(), TUNING_MAP_SIZE), TuningCalcValue(GetTuning(), TUNING_RING_OUT));
	}
#ifdef _DEBUG
	if (oldScene != m_Scene.GetScene()) {
		const SCENE scene = m_Scene.GetScene();
		const char* name = scene == SCENE_TITLE ? "ロビー" : scene == SCENE_MATCH ? "試合"
			: scene == SCENE_RESULT ? "結果" : scene == SCENE_PAUSE ? "試合中のメニュー" : "メニュー";
		hal::dout << "シーン：" << name << std::endl;
	}
#endif
	for (int k = 0; k < m_HumanCount; ++k) {
		m_Huds[m_Humans[k]].Update();
		m_Visors[m_Humans[k]].Update();
	}
	if (IsDemo()) {
		for (auto& hud : m_Huds) hud.Update();
		UpdateDemoCamera();
	}
	// 展示デモは遊んでいる人がいないので、床の矢印は出さない。
	if (m_Scene.GetScene() == SCENE_MATCH && !m_Scene.IsTutorial() && GetRule() == GAME_RULE_GAME && m_Match.IsPlaying()) m_CapsuleGuide.Update(GetViewSlot(), !IsDemo());
	FinishFrame(onlineFrame);
}

void Game::FinishFrame(int32_t onlineFrame)
{
	if (onlineFrame >= 0 && (onlineFrame + 1) % LOCKSTEP_CHECKSUM_INTERVAL == 0) {
		LOCKSTEP_STATE states[FIGHTER_COUNT];
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const Fighter& fighter = m_Fighters.GetFighter(slot);
			const XMFLOAT3 position = fighter.GetPosition();
			const ArmManager& arms = m_Arms[slot];
			states[slot] = { { position.x, position.y, position.z }, fighter.GetPercent(), m_Fighters.GetScore(slot),
				{ ARM_TYPE_NONE, ARM_TYPE_NONE }, { 0, 0 }, fighter.GetHitstopFrames() };
			if (fighter.IsHuman()) {
				for (int hand = 0; hand < 2; ++hand) {
					states[slot].ArmTypes[hand] = arms.GetType(hand);
					states[slot].ArmUses[hand] = arms.GetDurability(hand);
				}
			}
		}
		m_Net.RecordChecksum(onlineFrame, states);
	}
	UpdatePadLights();
}

void Game::Draw() const
{
	// ライト（斜め上から当たる白い光）
	LIGHT light{};
	light.Diffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
	light.Ambient = { 0.3f, 0.3f, 0.3f, 1.0f };
	light.Direction = { 0.5f, -1.0f, 0.8f, 0.0f };
	const SCENE scene = m_Scene.GetScene();
	if (scene != SCENE_MATCH && scene != SCENE_PAUSE) {
		// メニューの背景：ステージのまわりをゆっくり回るカメラで3Dを小さく描き、ぼかしておく（貼るのは CodexMenu::Draw）。
		if (BackdropBegin()) {
			m_CodexMenu.SetBackdropCamera(m_Stage.GetStage());
			light.Enable = TRUE;
			Shader_SetLight(light);
			m_Stage.Draw();
			if (scene == SCENE_MAP_SELECT || scene == SCENE_RESULT) m_Gimmick.Draw(-1);
			else {
				// マップ選択と表彰台では、試合中の体と腕を背景に重ねない。
				m_Fighters.Draw(-1);
				for (int j = 0; j < m_FightingCount; ++j) m_Arms[m_Fighting[j]].Draw();
			}
			BackdropEnd();
		}
		// メニューの UI は、ぼかした背景の上に2Dで描く。
		SetViewport(0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
		SetDepthEnable(false);
		light.Enable = FALSE;
		Shader_SetLight(light);
		m_CodexMenu.Draw(m_Scene, scene == SCENE_RESULT ? m_Fighters.GetVersus() : m_Participants,
			m_Net, m_JoinAddress, m_LobbyCharacters, GetTuning(), m_ArmCosts,
			SettingsCalcEquals(GetOptionSettings(), m_SavedSettings), m_ControlGuide, m_TutorialLateLimit);
		// 接続の問題はウィンドウ表示中にも読めるよう、メニューの上へ出す。
		m_Huds[0].DrawCornerWarning(m_Net);
		return;
	}
	if (scene == SCENE_MATCH && m_StrongestCapsule.GetIntroFrame()) {
		SetViewport(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
		const VEC3 p = m_StrongestCapsule.GetPosition();
		const XMVECTOR target = XMVectorSet(p.X, p.Y + 0.85f, p.Z, 1);
		const XMVECTOR eye = XMVectorAdd(target, XMVectorSet(2.4f, 2.5f, -4.0f, 0));
		Shader_SetViewMatrix(XMMatrixLookAtLH(eye, target, XMVectorSet(0, 1, 0, 0)));
		Shader_SetProjectionMatrix(XMMatrixPerspectiveFovLH(XM_PIDIV4, (float)SCREEN_WIDTH / SCREEN_HEIGHT, 0.05f, 300.0f));
		SetDepthEnable(true);
		light.Enable = TRUE;
		Shader_SetLight(light);
		m_Stage.Draw();
		SetDepthEnable(false);
		m_StrongestCapsule.DrawIntro(m_CalmEffects);
		light.Enable = FALSE;
		Shader_SetLight(light);
		Hud::DrawIntro(m_Match.GetRemainingSeconds(), m_StrongestCapsule.GetIntroFrame());
		if (IsDemo()) Hud::DrawDemoGuide();
		return;
	}
	const bool drawCapsules = GetRule() == GAME_RULE_GAME && (scene == SCENE_MATCH || scene == SCENE_RESULT);

	// 全員の計算は続け、この PC の視点だけを描く。
	const int slot = GetViewSlot();
	const bool drawGuide = drawCapsules && !m_Scene.IsTutorial() && m_Match.IsPlaying(); // 案内は試合中だけ（ポーズ中はカプセルも描かない）
	const Camera& camera = m_Cameras[slot];
	SetViewport(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
	bool filming = false;
#ifdef _DEBUG
	filming = m_Film.IsActive(); // 撮影モード：決めた位置のカメラで描き、場外の帯と UI は描かない
#endif

	// ---- 3D描画 ----
	SetDepthEnable(true);
	camera.Draw();
#ifdef _DEBUG
	if (filming) m_Film.SetCamera((float)SCREEN_WIDTH / SCREEN_HEIGHT);
#endif
	light.Enable = TRUE;
	Shader_SetLight(light);

	m_Stage.Draw();
#ifdef _DEBUG
	if (filming) m_Film.DrawFloorGrid();
#endif
	// 場外の壁の帯は、ほかの物と同じく奥行きを比べて描く（景観・地形・柱の奥なら隠れる）。
	if (!filming) {
		// 復活を待っている人（場外になった人）の場所の壁を、RING OUT! にする。
		VEC3 outs[FIGHTER_COUNT];
		int outCount = 0;
		for (int j = 0; j < m_FightingCount; ++j) {
			const Fighter& fighter = m_Fighters.GetFighter(m_Fighting[j]);
			if (!fighter.IsActive()) outs[outCount++] = fighter.GetOutPosition();
		}
		m_RingOutWall.Draw(m_Stage.GetStage(), outs, outCount);
	}
	m_Gimmick.Draw(m_HumanCount > 0 ? slot : -1);
	if (drawCapsules) m_ArmCapsule.Draw();
	if (drawGuide && !filming) m_CapsuleGuide.DrawFloor(); // 奥行きを書かないので、あとから描く体・腕・光の柱が上に重なる
	if (drawCapsules && !m_Scene.IsTutorial()) m_StrongestCapsule.Draw();
	m_Fighters.Draw(filming ? -1 : camera.GetTarget());
	for (int j = 0; j < m_FightingCount; ++j) m_Arms[m_Fighting[j]].Draw();
	for (int j = 0; j < m_FightingCount; ++j) m_Arms[m_Fighting[j]].DrawFading();
	if (m_HumanCount > 0) m_Arms[slot].DrawGuide(); // 技の案内は、使っている本人の画面だけに出す
	m_Effects.Draw(); // 半透明の粒は、不透明な物のあとに描く
	m_Toys.Draw();

	// ---- 2D描画（UI）：3Dの上に重ねるので最後に描く ----
	SetDepthEnable(false);
	light.Enable = FALSE;
	Shader_SetLight(light);

	if (!m_Net.IsOnline()) m_HitboxView.Draw(m_Fighters); // 当たり判定は、奥行きを比べずに全部の上へ重ねる（F8）
	// UI は奥から：バイザーの枠 → 今の HUD → 腕パネルと演出
	if (filming) return;
	if (IsDemo()) {
		if (drawGuide) m_CapsuleGuide.DrawHud(m_Huds[slot].IsCenterBusy());
		m_Huds[slot].Draw();
		Hud::DrawDemoGuide();
		return;
	}
	m_Visors[slot].DrawBack();
	if (drawGuide) m_CapsuleGuide.DrawHud(m_Huds[slot].IsCenterBusy());
	m_Huds[slot].Draw();
	m_Visors[slot].DrawFront(m_Huds[slot].IsCenterBusy());
	if (scene == SCENE_MATCH && m_Scene.IsTutorial()) DrawTutorial();
	// 操作一覧は開始のカウントダウンと試合中だけ出す（ポーズ・時間切れでは出さない）。
	if (scene == SCENE_MATCH && m_Match.GetState() != MATCH_STATE_FINISHED) m_Huds[0].DrawControlGuide(m_ControlGuide);
	// 試合中のメニューは、止まった試合の画面の上に重ねる。
	if (scene == SCENE_PAUSE) m_CodexMenu.DrawPause(m_Scene);
	if (m_Fullscreen) m_Huds[0].DrawCornerWarning(m_Net);
}

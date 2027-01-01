#include "game/arm.h"
#include "audio/se.h"
#include "game/fighter.h"
#include "game/fightermanager.h"
#include "core/gametime.h"
#include "game/arm_bare.h"
#include "game/arm_hammer.h"
#include "game/arm_knuckle.h"
#include "game/arm_flail.h"
#include "game/arm_laser.h"
#include "game/arm_katana.h"
#include "game/arm_missile.h"
#include "game/arm_spear.h"
#include "game/arm_strongest.h"
#include "game/tentacle.h"
#include "input/pad.h"
#include "game/camera.h"
#include "game/stage.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "physics/grapplecalc.h"
#include "physics/tentaclecalc.h"
#include "render/model.h"
#include "render/shape.h"
#include <memory>
#include <algorithm>

#ifdef _DEBUG
#include "core/debug_ostream.h"
#include <iostream>
#endif

// 調整用の値（今後追加する腕も、取付位置と待機方向はここを使う）
static constexpr float ARM_REST_PITCH = XMConvertToRadians(-75.0f); // 待機の腕を正面から 75° 下げる（体の横に垂らす）
static constexpr float ARM_REST_SPREAD = XMConvertToRadians(8.0f); // 片側ずつ外へ開く角度
// メカの胸の高さと横幅に合わせ、Fighter の足元を基準に固定する。
static constexpr XMFLOAT4 HOLD_COLOR{ 1.0f, 0.7f, 0.2f, 1.0f };
static constexpr float STUB_RADIUS = 0.06f; // モデルのない腕の円柱の半径。
static constexpr float STRIKE_PITCH_MAX = XMConvertToRadians(70.0f); // 狙う相手へ攻撃の当たりを上下に傾ける最大の角度。
static constexpr float METEOR_POWER = 2.2f;
static constexpr int METEOR_EXTRA_HITSTOP = 2; // 当てられた側だけに足すフレーム数。
static constexpr int RANGE_RING_POINTS = 32; // 当たる範囲の円に並べる球の数。
static constexpr float RANGE_RING_RADIUS = 0.08f; // 当たる範囲の円に並べる球の半径。
static constexpr ACTION ARM_ACTIONS[] = { ACTION_ARM_LEFT, ACTION_ARM_RIGHT };
static constexpr PARTICLE_COLOR PICKUP_RING_COLOR{ 0.5f, 1.0f, 0.7f, 1.0f }; // 腕カプセルを拾ったときの足元の輪の色
static constexpr int WEAR_DURABILITY = 25; // 耐久がこれ以下になったら、腕から煙と火花を出す
static constexpr float WEAR_SMOKE_SECONDS = 0.25f; // その煙を出す間隔
static constexpr int WEAR_SPARK_EVERY = 3; // 煙の何回に1回、小さな火花も出すか
// 装備時の耐久は全腕共通。素手は0。
static constexpr int ARM_MAX_DURABILITY = 100;
// 攻撃で減る量は physics/armcostcalc の表（デバッグ用ウィンドウで変えられる）。
static_assert(ARM_COST_ROW_TENTACLE == ARM_TYPE_TENTACLE && ARM_COST_ROW_MISSILE == ARM_TYPE_MISSILE, "減る量の表の行は ARM_TYPE と同じ順にする");

static_assert(ARM_TYPE_COUNT <= ACTION_EQUIP_NUMBER_COUNT, "腕の番号は通信で送れる数までにする");

template<class T>
static std::unique_ptr<Arm> CreateArm(int hand, const ARM_LINKS& links)
{
	return std::make_unique<T>(hand, links);
}

// 新しい腕は Arm を派生し、この1行を CreateArm<腕のクラス> にする。
// nullptr の種類は読み込まず、数字キーでも選べない。
using ArmFactory = std::unique_ptr<Arm> (*)(int hand, const ARM_LINKS& links);
static const ArmFactory ARM_FACTORIES[ARM_TYPE_COUNT] = {
	CreateArm<TentacleArm>, // 触手
	CreateArm<HammerArm>, // ハンマー
	CreateArm<KnuckleArm>, // ナックル
	CreateArm<LaserArm>, // レーザー
	CreateArm<KatanaArm>, // 刀
	CreateArm<FlailArm>, // モーニングスター
	CreateArm<SpearArm>, // 槍
	CreateArm<MissileArm>, // ミサイル
	CreateArm<StrongestArm>, // 最強アーム
	CreateArm<BareArm>, // 素手
};
static const char* const ARM_NAMES[ARM_TYPE_COUNT] = {
	"触手", "ハンマー", "ナックル", "レーザー", "刀", "モーニングスター", "槍", "ミサイル", "最強アーム", "素手"
};

void ArmManager::ChangeType(int hand, int next, int direction)
{
	if (next < 0 || next >= ARM_TYPE_COUNT || ARM_FACTORIES[next] == nullptr || next == m_Types[hand]) return;
	m_Arms[hand][m_Types[hand]]->Unequip();
	const Fighter& player = m_Links.Fighters->GetFighter(m_Links.Slot);
	const ACTION action = ARM_ACTIONS[hand];
	// 前の装備で押し始めた入力は持ち越さない。
	m_Presses[hand].Reset(player.IsPress(action) && !player.IsTrigger(action));
	m_Types[hand] = (ARM_TYPE)next;
	m_Uses[hand].Reset(next == ARM_TYPE_NONE ? 0 : ARM_MAX_DURABILITY);
	m_Arms[hand][next]->m_Used = 0;
	m_ChangeDirections[hand] = direction;
#ifdef _DEBUG
	hal::dout << "腕：" << (hand == 0 ? "左" : "右") << " → " << ArmGetName(m_Types[hand]) << std::endl;
#endif
}

void ArmManager::Initialize(Stage& stage, FighterManager& fighters, int slot, Camera& camera)
{
	m_Links = { &fighters, slot, &camera, &stage, this };
	m_Rule = GAME_RULE_DEBUG;
	m_Types[0] = m_Types[1] = ARM_TYPE_TENTACLE;
	m_SelectedHand = 0;
	m_ChangeDirections[0] = m_ChangeDirections[1] = 1;
	for (auto& durability : m_Uses) durability.Reset(ARM_MAX_DURABILITY);
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
		if (ARM_FACTORIES[type] == nullptr) continue;
		for (int hand = 0; hand < 2; ++hand) {
			auto& arm = m_Arms[hand][type];
			arm = ARM_FACTORIES[type](hand, m_Links);
			arm->m_ArmorColor = type < ARM_TYPE_STRONGEST ? ARM_CAPSULE_COLORS[type] : ARM_THEME_COLORS[type];
		}
	}
	// 足場への引っぱりは両手で同時に行わず、後から付いた手へ受け持ちを渡す。
	static_cast<TentacleArm&>(*m_Arms[0][ARM_TYPE_TENTACLE]).ConnectOtherArm(static_cast<TentacleArm&>(*m_Arms[1][ARM_TYPE_TENTACLE]));
	Reset();
}

void ArmManager::Finalize(void)
{
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
		for (int hand = 0; hand < 2; ++hand) m_Arms[hand][type].reset();
	}
}

void ArmManager::Reset(void)
{
	const Fighter& player = m_Links.Fighters->GetFighter(m_Links.Slot);
	for (int hand = 0; hand < 2; ++hand) {
		m_Arms[hand][m_Types[hand]]->Reset();
		for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
			if (type != m_Types[hand]) m_Arms[hand][type]->ClearLeftover();
		}
		BreakExhaustedArm(hand);
		m_Presses[hand].Reset(player.IsPress(ARM_ACTIONS[hand]));
	}
	m_LastActiveHand = -1;
	m_LastBodyHand = -1;
}

void ArmManager::ResetForMatch(GAME_RULE rule, const MATCH_TUNING& tuning)
{
	m_Rule = rule;
	m_Tuning = tuning;
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Rule == GAME_RULE_GAME) ChangeType(hand, ARM_TYPE_NONE);
		else if (m_Types[hand] == ARM_TYPE_NONE) ChangeType(hand, ARM_TYPE_TENTACLE);
	}
	Reset();
}

void ArmManager::ResetForRespawn()
{
	ResetForMatch(m_Rule, m_Tuning);
}

bool ArmManager::DropStrongest()
{
	if (m_Rule != GAME_RULE_GAME || (m_Types[0] != ARM_TYPE_STRONGEST && m_Types[1] != ARM_TYPE_STRONGEST)) return false;
	PlayOwnSe(SE_STRONG_DEFEAT);
	for (int hand = 0; hand < 2; ++hand) ChangeType(hand, ARM_TYPE_NONE);
	return true;
}

bool ArmManager::TryEquipStrongest()
{
	if (m_Rule != GAME_RULE_GAME) return false;
	for (int hand = 0; hand < 2; ++hand) ChangeType(hand, ARM_TYPE_STRONGEST);
	return true;
}

bool ArmManager::IsUnbreakable(int hand) const
{
	return hand >= 0 && hand < 2 && m_Types[hand] == ARM_TYPE_STRONGEST;
}

void ArmManager::ResetEquip(void)
{
	for (int hand = 0; hand < 2; ++hand) ChangeType(hand, ARM_TYPE_TENTACLE);
	m_SelectedHand = 0;
}

bool ArmManager::TryEquipPickup(ARM_TYPE type)
{
	if (m_Rule != GAME_RULE_GAME || type < 0 || type >= ARM_TYPE_NONE || ARM_FACTORIES[type] == nullptr) return false;
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Types[hand] != ARM_TYPE_NONE) continue;
		ChangeType(hand, type);
		PlayOwnSe(hand == 0 ? SE_ARM_FIT_L : SE_ARM_FIT_R);
		if (m_Types[1 - hand] != ARM_TYPE_NONE) PlayOwnSe(SE_ARM_PAIR);
		m_Links.Fighters->SpawnBodyEffect(m_Links.Slot, EFFECT_SPARKLE, m_Links.Fighters->GetBodyPoint(m_Links.Slot, 0.6f), { 0.0f, 1.0f, 0.0f });
		m_Links.Fighters->SpawnBodyEffect(m_Links.Slot, EFFECT_FEET_RING, m_Links.Fighters->GetBodyPoint(m_Links.Slot, 0.05f), { 0.0f, 1.0f, 0.0f }, &PICKUP_RING_COLOR);
		return true;
	}
	return false;
}

void ArmManager::EquipTutorial(ARM_TYPE type)
{
	if (type == ARM_TYPE_STRONGEST) {
		TryEquipStrongest();
		return;
	}
	if (IsUnbreakable(0)) ChangeType(0, ARM_TYPE_NONE);
	if (IsUnbreakable(1) || (m_Types[0] != ARM_TYPE_NONE && m_Types[1] != ARM_TYPE_NONE))
		ChangeType(1, ARM_TYPE_NONE);
	TryEquipPickup(type);
}

void ArmManager::UpdateEquip(const Fighter& player)
{
	bool available[ARM_TYPE_COUNT];
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) available[type] = ARM_FACTORIES[type] != nullptr;
	available[ARM_TYPE_NONE] = false;
	if (player.IsTrigger(ACTION_EQUIP_HAND_LEFT)) m_SelectedHand = 0;
	if (player.IsTrigger(ACTION_EQUIP_HAND_RIGHT)) m_SelectedHand = 1;
	const int direction = int(player.IsTrigger(ACTION_EQUIP_NEXT)) - int(player.IsTrigger(ACTION_EQUIP_PREV));
	const ACTION_EQUIP_KEY key = player.GetEquipInput();
	const int direct = ArmCalcSelect(key.Number, available, ARM_TYPE_COUNT);
	if (direction != 0 && (key.Hand != m_SelectedHand || direct < 0)) {
		ChangeType(m_SelectedHand, ArmCalcCycle(m_Types[m_SelectedHand], direction, available, ARM_TYPE_COUNT), direction);
	}
	for (int hand = 0; hand < 2; ++hand) {
		if (key.Hand == hand) {
			// 同じ番号で付け直したときも耐久を100へ戻す（DEBUGだけがこの関数を呼ぶ）。
			if (direct >= 0 && direct == m_Types[hand]) m_Uses[hand].Reset(ARM_MAX_DURABILITY);
			ChangeType(hand, direct);
		}
	}
}

bool ArmManager::IsDurabilityLocked() const
{
	return TuningCalcIsUnlimitedUses(m_Tuning);
}

bool ArmManager::CanBreak() const
{
	return !IsDebug() && !IsDurabilityLocked();
}

void ArmManager::PlayOwnSe(SE_ID id) const
{
	const XMFLOAT3 p = m_Links.Fighters->GetFighter(m_Links.Slot).GetPosition();
	SePlayAt(id, { p.x, p.y, p.z }, m_Links.Slot);
}

void ArmManager::SpawnBreakEffects(int hand, const VEC3& direction)
{
	const VEC3 shoulder = m_Arms[hand][m_Types[hand]]->GetDrawShoulder();
	m_Links.Fighters->SpawnEffect(EFFECT_ARM_DEBRIS, shoulder, direction);
	m_Links.Fighters->SpawnEffect(EFFECT_FLASH_WHITE, shoulder, { 0.0f, 1.0f, 0.0f });
	const XMFLOAT4 color = ARM_THEME_COLORS[m_Types[hand]];
	m_Links.Fighters->SpawnArmBreak(shoulder, { color.x, color.y, color.z, color.w });
}

void ArmManager::UpdateWearEffects(float dt)
{
	for (int hand = 0; hand < 2; ++hand) {
		const int durability = GetDurability(hand);
		if (m_Types[hand] == ARM_TYPE_NONE || durability < 0 || durability > WEAR_DURABILITY) {
			m_WearSeconds[hand] = 0.0f;
			m_WearWarned[hand] = false;
			continue;
		}
		// 耐久わずかになった瞬間に、壊れる前の警告の音を1回。
		if (!m_WearWarned[hand]) {
			m_WearWarned[hand] = true;
			PlayOwnSe(SE_ARM_LOW);
			PlayOwnSe(SE_ARM_CREAK);
		}
		m_WearSeconds[hand] -= dt;
		if (m_WearSeconds[hand] > 0.0f) continue;
		m_WearSeconds[hand] = WEAR_SMOKE_SECONDS;
		const VEC3 shoulder = m_Arms[hand][m_Types[hand]]->GetDrawShoulder();
		m_Links.Fighters->SpawnEffect(EFFECT_ARM_SMOKE, shoulder, { 0.0f, 1.0f, 0.0f });
		if (++m_WearCount[hand] % WEAR_SPARK_EVERY == 0) m_Links.Fighters->SpawnEffect(EFFECT_SPARK_TINY, shoulder, { 0.0f, 1.0f, 0.0f });
	}
}

void ArmManager::BreakExhaustedArm(int hand)
{
	if (!CanBreak() || m_Types[hand] == ARM_TYPE_NONE || !m_Uses[hand].IsExhausted()) return;
	const Arm& arm = *m_Arms[hand][m_Types[hand]];
	if (!arm.IsActive() && !arm.IsBusy()) {
		SpawnBreakEffects(hand, { 0.0f, 1.0f, 0.0f });
		++m_BreakCounts[hand];
		ChangeType(hand, ARM_TYPE_NONE);
		PlayOwnSe(SE_ARM_BREAK);
		PlayOwnSe(SE_ARM_DEBRIS);
	}
}

int ArmManager::GetOtherHandLock(const Fighter& player, float dt) const
{
	// すでに跳躍中の手を優先する。両手で同時に発動するときは、更新順に左手を優先する。
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->LocksOtherHand()) return hand;
	}
	for (int hand = 0; hand < 2; ++hand) {
		const Arm& arm = *m_Arms[hand][m_Types[hand]];
		if (CanUseArm(hand) && arm.WillLockOtherHandOnHoldTrigger()
			&& m_Presses[hand].WillTriggerHold(player.IsPress(ARM_ACTIONS[hand]), dt)) return hand;
	}
	return -1;
}

bool ArmManager::StepBodyMotion(PlayerBodyCalc& body, const Fighter& player, float dt) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->StepBodyMotion(body, player.IsTrigger(ARM_ACTIONS[hand]), dt)) return true;
	}
	return false;
}

ARM_RECOVERY ArmManager::GetRecovery() const
{
	const ARM_RECOVERY left = m_Arms[0][m_Types[0]]->GetRecovery();
	const ARM_RECOVERY right = m_Arms[1][m_Types[1]]->GetRecovery();
	return left.Rest > right.Rest ? left : right;
}

bool ArmManager::ReplacesLandingDust() const
{
	return m_Arms[0][m_Types[0]]->ReplacesLandingDust() || m_Arms[1][m_Types[1]]->ReplacesLandingDust();
}

void ArmManager::Update(bool playing)
{
	m_AttackInput = {};
	const Fighter& player = m_Links.Fighters->GetFighter(m_Links.Slot);
	if (m_Rule == GAME_RULE_DEBUG) UpdateEquip(player);
	if (!playing) return;
	// ヒットストップで止まっている間は、腕も止める（出している攻撃・ためをそのまま待たせる）。
	if (player.IsInHitstop()) return;
	// GAME の復活時の装備リセットは、カプセルの取得前に Game が済ませる。
	if (m_Rule == GAME_RULE_GAME && player.DidRespawn()) return;
	// 中断中に押していた入力は、使えるようになっても一度離すまで引き継がない。
	const bool interrupted = !player.CanUseArms() || player.DidRespawn() || player.IsStatus(STATUS_STUN);
	if (interrupted) {
		m_LastActiveHand = -1;
		m_LastBodyHand = -1;
	}
	const float dt = GameTimeGetDeltaTime();
	const int lockingHand = interrupted ? -1 : GetOtherHandLock(player, dt);
	UpdateWearEffects(dt);
	for (int hand = 0; hand < 2; ++hand) {
		Arm& arm = *m_Arms[hand][m_Types[hand]];
		const bool pressed = player.IsPress(ARM_ACTIONS[hand]);
		if (interrupted) {
			arm.Interrupt();
			m_Presses[hand].Reset(pressed);
		}
		else {
			const bool wasActive = arm.IsActive();
			const bool wasLocking = arm.LocksOtherHand();
			const bool canUse = CanUseArm(hand);
			// 回転で耐久が尽きたモーニングスターに、鉄球を投げ終えるための入力を渡す。
			const bool finishingHold = !canUse && m_Types[hand] == ARM_TYPE_FLAIL && m_Presses[hand].IsHolding();
			ARM_INPUT input{};
			// もう片手の現在の動作を見て、禁止中の入力は離して押し直すまで受け付けない。
			const Arm& otherArm = *m_Arms[1 - hand][m_Types[1 - hand]];
			if (wasLocking || otherArm.LocksOtherHand() || (lockingHand >= 0 && lockingHand != hand)) {
				m_Presses[hand].Reset(pressed);
			}
			else if (canUse || arm.IsHolding() || finishingHold) { // 最後の1回でつかんだ相手も投げられるようにする。
				input = m_Presses[hand].Step(pressed, dt, arm.CanTakeTap(), arm.CanTakeHold(), arm.GetHoldTiming());
			}
			else m_Presses[hand].Reset(pressed);
			if (m_Types[hand] != ARM_TYPE_NONE) {
				m_AttackInput.Tap |= input.Tap;
				m_AttackInput.HoldTriggered |= input.HoldTriggered;
			}
			arm.Update(input);
			if (wasActive != arm.IsActive() && SeIsListener(m_Links.Slot)) {
				SePlay(arm.IsActive() ? SE_ARM_SET : SE_ARM_STOW, 0.26f);
			}
			if (finishingHold) m_Presses[hand].Reset(pressed);
			if ((!wasActive && arm.IsActive()) || (!wasLocking && arm.LocksOtherHand())) {
				m_LastActiveHand = hand;
				m_LastBodyHand = hand;
			}
		}
		if (!IsDurabilityLocked() && !IsUnbreakable(hand)) m_Uses[hand].Consume(arm.m_Used);
		arm.m_Used = 0;
		BreakExhaustedArm(hand);
	}
	// 外した腕の、地面に残る攻撃も進める。
	for (int hand = 0; hand < 2; ++hand) {
		for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
			if (type != m_Types[hand]) m_Arms[hand][type]->UpdateLeftover();
		}
	}
}

void ArmManager::Draw(void) const
{
	// 地面に残る攻撃は、外した腕の分も、持ち主が復活待ちでも描く。
	for (int hand = 0; hand < 2; ++hand) {
		for (int type = 0; type < ARM_TYPE_COUNT; ++type) m_Arms[hand][type]->DrawLeftover();
	}
	if (!m_Links.Fighters->IsActive(m_Links.Slot)) return;
	// 復活後の無敵中は、体と同じく点滅させる。
	if (m_Links.Fighters->GetFighter(m_Links.Slot).IsBlinkHidden()) return;
	for (int hand = 0; hand < 2; ++hand) m_Arms[hand][m_Types[hand]]->Draw();
}

void ArmManager::DrawFading() const
{
	if (!m_Links.Fighters->IsActive(m_Links.Slot)) return;
	// 復活後の無敵中は、体と同じく点滅させる。
	if (m_Links.Fighters->GetFighter(m_Links.Slot).IsBlinkHidden()) return;
	for (int hand = 0; hand < 2; ++hand) m_Arms[hand][m_Types[hand]]->DrawFading();
}

void ArmManager::DrawGuide() const
{
	if (!m_Links.Fighters->IsActive(m_Links.Slot)) return;
	for (int hand = 0; hand < 2; ++hand) m_Arms[hand][m_Types[hand]]->DrawGuide();
}

bool ArmManager::IsActive(void) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->IsActive()) return true;
	}
	return false;
}

int ArmManager::GetActiveHands(void) const
{
	int hands = 0;
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->IsActive()) hands |= 1 << hand;
	}
	return hands;
}

bool ArmManager::LocksFacing(void) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->LocksFacing()) return true;
	}
	return false;
}

bool ArmManager::IsHolding(void) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->IsHolding()) return true;
	}
	return false;
}

bool ArmManager::IsAiming(void) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->IsAiming()) return true;
	}
	return false;
}

float ArmManager::GetAimCharge(void) const
{
	float charge = -1.0f;
	for (int hand = 0; hand < 2; ++hand) charge = (std::max)(charge, m_Arms[hand][m_Types[hand]]->GetAimCharge());
	return charge;
}

float ArmManager::GetHoldCharge(int hand) const
{
	if (hand < 0 || hand > 1 || m_Types[hand] == ARM_TYPE_LASER) return -1.0f;
	return m_Presses[hand].GetChargeRatio();
}

bool ArmManager::WantsHardLock(void) const
{
	for (int hand = 0; hand < 2; ++hand) {
		if (m_Arms[hand][m_Types[hand]]->WantsHardLock()) return true;
	}
	return false;
}

bool ArmManager::AllowsTargetSwitch(void) const
{
	// もう片手の腕の許しで、ハードロックの相手が替わらないようにする。
	for (int hand = 0; hand < 2; ++hand) {
		const Arm& arm = *m_Arms[hand][m_Types[hand]];
		if (arm.WantsHardLock() && arm.AllowsTargetSwitch()) return true;
	}
	return false;
}

int ArmManager::GetActiveHand() const
{
	// 投げ終わって判定が待機へ戻っても、描画だけの振り抜きは最後まで見せる。
	const auto active = [this](int hand) {
		return m_Arms[hand][m_Types[hand]]->IsActive() || GetBodyClip(hand).Active;
	};
	// 両手の攻撃が同じフレームに始まれば、後で処理した手を優先する。
	if (m_LastBodyHand >= 0 && active(m_LastBodyHand)) return m_LastBodyHand;
	for (int hand = 0; hand < 2; ++hand) {
		if (active(hand)) return hand;
	}
	return -1;
}

ARM_BODY_CLIP ArmManager::GetBodyClip(int hand) const
{
	if (hand != 0 && hand != 1) return {};
	// 両手で出す技の間は、もう片方の手も同じ姿勢にする。
	const Arm& other = *m_Arms[1 - hand][m_Types[1 - hand]];
	if (other.PosesBothHands()) return other.GetBodyClip();
	return m_Arms[hand][m_Types[hand]]->GetBodyClip();
}

ARM_TYPE ArmManager::GetType(int hand) const
{
	return hand >= 0 && hand < 2 ? m_Types[hand] : ARM_TYPE_COUNT;
}

int ArmManager::GetDurability(int hand) const
{
	if (hand < 0 || hand >= 2) return 0;
	return IsDurabilityLocked() || IsUnbreakable(hand) ? -1 : m_Uses[hand].GetRemaining();
}

void ArmManager::SetDurability(int hand, int value)
{
	if (hand < 0 || hand >= 2 || m_Types[hand] == ARM_TYPE_NONE || IsUnbreakable(hand)) return;
	m_Uses[hand].Reset((std::max)(0, (std::min)(ARM_MAX_DURABILITY, value)));
	BreakExhaustedArm(hand);
}

bool ArmManager::CanUseArm(int hand) const
{
	return hand >= 0 && hand < 2 && (!CanBreak() || !m_Uses[hand].IsExhausted());
}

int ArmManager::GetChangeDirection(int hand) const
{
	return hand == 0 || hand == 1 ? m_ChangeDirections[hand] : 1;
}

float ArmManager::GetMoveScale() const
{
	return fminf(m_Arms[0][m_Types[0]]->GetMoveScale(), m_Arms[1][m_Types[1]]->GetMoveScale());
}

bool ArmManager::BlocksJump() const
{
	return m_Arms[0][m_Types[0]]->BlocksJump() || m_Arms[1][m_Types[1]]->BlocksJump();
}

bool ArmManager::BlocksDash() const
{
	return m_Arms[0][m_Types[0]]->BlocksDash() || m_Arms[1][m_Types[1]]->BlocksDash();
}

GUARD ArmManager::GetGuard() const
{
	return GuardCalcStronger(m_Arms[0][m_Types[0]]->GetGuard(), m_Arms[1][m_Types[1]]->GetGuard());
}

VEC3 ArmManager::GetRushVelocity() const
{
	const int first = m_LastActiveHand == 1 ? 1 : 0;
	const VEC3 velocity = m_Arms[first][m_Types[first]]->GetRushVelocity();
	if (velocity.X != 0.0f || velocity.Z != 0.0f) return velocity;
	const int other = 1 - first;
	return m_Arms[other][m_Types[other]]->GetRushVelocity();
}

const char* ArmGetName(ARM_TYPE type)
{
	return type >= 0 && type < ARM_TYPE_COUNT ? ARM_NAMES[type] : "不明";
}

// アイコンの画像（並びは ARM_TYPE と同じ。素手は出さない）。形は tools/make_arm_icons.py で作る
static constexpr const char* ARM_ICON_FILES[ARM_TYPE_COUNT] = {
	"assets/textures/ui/arm_tentacle.png", "assets/textures/ui/arm_hammer.png", "assets/textures/ui/arm_knuckle.png",
	"assets/textures/ui/arm_laser.png", "assets/textures/ui/arm_katana.png", "assets/textures/ui/arm_flail.png",
	"assets/textures/ui/arm_spear.png", "assets/textures/ui/arm_missile.png", "assets/textures/ui/arm_strongest.png", nullptr,
};

const char* ArmGetIconFile(ARM_TYPE type)
{
	return type >= 0 && type < ARM_TYPE_COUNT ? ARM_ICON_FILES[type] : nullptr;
}

void Arm::ConsumeDurability(int cost)
{
	if (GetDurability() >= 0) m_Used += TuningCalcDurabilityCost(cost, GetTuning());
}

int Arm::GetCost(ARM_COST_ROW row, ARM_COST_ITEM item) const
{
	return m_Links.Arms->GetCosts().Values[row][item];
}

int Arm::GetDurability() const
{
	return m_Links.Arms->GetDurability(m_Hand);
}

bool Arm::CanUse() const
{
	return m_Links.Arms->CanUseArm(m_Hand);
}

const MATCH_TUNING& Arm::GetTuning() const
{
	return m_Links.Arms->GetTuning();
}

Fighter& Arm::GetPlayer() const
{
	return GetFighters().GetFighter(GetSlot());
}

bool Arm::IsOffStage() const
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	const STAGE& stage = GetStage().GetStage();
	return feet.y < stage.TopY || !StageCalcIsOnPlatform(stage, feet.x, feet.z);
}

bool Arm::CanEmitLandingWave(const VEC3& feet) const
{
	return StageCalcFindMover(GetStage().GetStage(), feet) == STAGE_MOVER_NONE;
}

VEC3 Arm::GetShoulder() const
{
	// 攻撃の起点はキャラによらず従来のメカの肩を使う。
	return GetShoulderAt({ 0.29f, 1.30f, 0.0f });
}

void Arm::PlaySe(SE_ID id, float volume) const
{
	SePlayAt(id, GetShoulder(), GetSlot(), -1, volume);
}

void Arm::PlayHitSe(SE_ID id, int target, float volume) const
{
	if (target < 0 || target >= FIGHTER_COUNT) {
		PlaySe(id, volume);
		return;
	}
	const XMFLOAT3 body = GetFighters().GetFighter(target).GetPosition();
	SePlayAt(id, { body.x, body.y, body.z }, GetSlot(), target, volume);
}

void Arm::PlaySeAt(SE_ID id, const VEC3& position, int target, float volume) const
{
	SePlayAt(id, position, GetSlot(), target, volume);
}

VEC3 Arm::GetDrawShoulder() const
{
	VEC3 shoulder, direction;
	float length = 0.0f;
	if (!GetPlayer().GetArmBone(GetHand(), shoulder, direction, length)) {
		return GetShoulderAt(CHARACTER_DATA::Get(GetPlayer().GetCharacter()).Shoulder);
	}
	// アニメの肩の骨に、腕ごとの取付のずらしをキャラの腕の大きさに合わせて足す（描画だけ）。
	const VEC3 mount = Vec3Scale(GetMountOffset(), GetDrawScale());
	const float outward = CHARACTER_DATA::Get(GetPlayer().GetCharacter()).ArmOutward;
	return ArmCalcShoulder(shoulder, GetPlayer().GetYaw(), GetHand(), mount.X + outward, mount.Y, mount.Z);
}

void Arm::BlendClipPose(VEC3& arm, VEC3& weapon) const
{
	VEC3 clipArm, clipWeapon;
	bool own = false;
	const float weight = GetPlayer().GetAttackArm(GetHand(), clipArm, clipWeapon, own);
	if (weight <= 0.0f) return;
	if (own) {
		arm = ArmCalcBlendDirection(arm, clipArm, weight);
		weapon = ArmCalcBlendDirection(weapon, clipWeapon, weight);
		return;
	}
	// もう一方の手の攻撃につられるときは、武器は今の持ち方のまま腕の動いた分だけ向きを変える。
	const VEC3 movedArm = ArmCalcBlendDirection(arm, clipArm, weight);
	weapon = ArmCalcBlendDirection(weapon, Vec3Add(weapon, Vec3Sub(movedArm, arm)), 1.0f);
	arm = movedArm;
}

float Arm::GetDrawScale() const
{
	return CHARACTER_DATA::Get(GetPlayer().GetCharacter()).ArmScale;
}

VEC3 Arm::GetShoulderAt(const VEC3& offset) const
{
	const int hand = GetHand();
	const XMFLOAT3 p = GetPlayer().GetPosition();
	const VEC3 mount = GetMountOffset();
	return ArmCalcShoulder({ p.x, p.y, p.z }, GetPlayer().GetYaw(), hand,
		offset.X + mount.X, offset.Y + mount.Y, offset.Z + mount.Z);
}

VEC3 Arm::GetRestDirection(float pitchOffset) const
{
	return ArmCalcRestDirection(GetPlayer().GetYaw(), GetHand(), ARM_REST_PITCH + pitchOffset, ARM_REST_SPREAD);
}

VEC3 Arm::GetForward() const
{
	const float yaw = GetPlayer().GetYaw();
	return { sinf(yaw), 0.0f, cosf(yaw) };
}

int Arm::GetAimTarget() const
{
	const int target = GetCamera().GetTarget();
	if (target < 0 || !GetFighters().GetTarget(target, GetSlot()).Available) return -1;
	return target;
}

VEC3 Arm::GetAim(bool keepHeight) const
{
	// 相手がいないとき：ロックオン中は画面の正面。フリーカメラでは、使い始めはスティックの向き（なければ体の向き）、
	// 使っている間は体の向き（使い始めの次のフレームでその向きへそろい、攻撃中は回らない）。
	const float yaw = !GetCamera().IsFreeLook() ? GetCamera().GetYaw()
		: IsActive() ? GetPlayer().GetYaw() : GetPlayer().GetFreeAimYaw(GetCamera().GetYaw());
	const VEC3 fallback{ sinf(yaw), 0.0f, cosf(yaw) };
	const int target = GetAimTarget();
	VEC3 center{};
	if (target >= 0) {
		const CAPSULE body = GetFighters().GetTarget(target, GetSlot()).Body;
		center = Vec3Scale(Vec3Add(body.Start, body.End), 0.5f);
	}
	// TentacleCalcAim は高さを捨てて水平にし、GrappleCalcAim は上下も含める。
	return keepHeight ? GrappleCalcAim(GetShoulder(), center, target >= 0, fallback)
		: TentacleCalcAim(GetShoulder(), center, target >= 0, fallback);
}

VEC3 Arm::GetStrikeDirection(const VEC3& flat) const
{
	const float pitch = GetAimTarget() >= 0 ? asinf(fmaxf(-1.0f, fminf(1.0f, GetAim(true).Y))) : 0.0f;
	return ArmCalcPitchDirection(flat, fmaxf(-STRIKE_PITCH_MAX, fminf(STRIKE_PITCH_MAX, pitch)));
}

VEC3 Arm::GetAerialStrikeDirection(const VEC3& flat, float defaultPitch) const
{
	return GetAimTarget() >= 0 ? GetStrikeDirection(flat) : ArmCalcPitchDirection(flat, defaultPitch);
}

bool Arm::LaunchMeleeTap(int target, const CAPSULE& strike, const CAPSULE& body, float up, float damage, float power, float maxHitstun) const
{
	FighterManager& fighters = GetFighters();
	VEC3 direction;
	const bool meteor = !GetPlayer().IsOnGround() && !fighters.GetFighter(target).IsHeld()
		&& AreaCalcMeteorDirection(strike, GetPlayer().GetBody(), body, direction);
	if (!meteor) direction = AreaCalcLaunchDirection(Vec3Sub(strike.End, strike.Start), up);
	if (!fighters.Launch(target, GetSlot(), direction, damage, meteor ? METEOR_POWER : power,
		maxHitstun, meteor ? METEOR_EXTRA_HITSTOP : 0)) return false;
	if (meteor) {
		fighters.SpawnEffect(EFFECT_RUSH_STREAK, fighters.GetBodyPoint(target, 0.75f), direction);
		PlayHitSe(SE_HAMMER_HIT, target);
	}
	return true;
}

void Arm::RequestCameraTurn(const VEC3& direction, int target) const
{
	m_Links.CameraObject->RequestAttackTurn(direction, target);
}

bool Arm::IsGuarding() const
{
	return m_Links.Arms->GetGuard().Kind != GUARD_NONE;
}

VEC3 Arm::DrawStubArm(const VEC3& direction, float length, const XMFLOAT4& color) const
{
	const VEC3 shoulder = GetDrawShoulder();
	const VEC3 hand = Vec3Add(shoulder, Vec3Scale(direction, length));
	ShapeDrawCylinder({ shoulder.X, shoulder.Y, shoulder.Z }, { hand.X, hand.Y, hand.Z }, STUB_RADIUS, color);
	return hand;
}

int Arm::Explode(const VEC3& center, float radius, float damage, float power, float up, int* affected,
	float maxHitstun, float baseScale) const
{
	GetFighters().ShowHitSphere({ center, radius }); // 当たり判定の表示（見た目だけ）
	int hits = 0;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetTarget(i, GetSlot());
		if (!target.Available || !CollisionSphereCapsule({ center, radius }, target.Body).Hit) continue;
		// 浮島や高台をはさんだ向こう（高台の下で爆発したときの上の相手など）には届かない。
		const VEC3 bodyCenter = Vec3Scale(Vec3Add(target.Body.Start, target.Body.End), 0.5f);
		if (StageCalcIsBlocked(GetStage().GetStage(), center, bodyCenter)) continue;
		const bool applied = GetFighters().Launch(i, GetSlot(), AreaCalcRadialDirection(center, target.Body, up, GetForward()), damage, power,
			maxHitstun, 0, baseScale);
		if (applied && affected != nullptr) ++*affected;
		++hits;
	}
	// 爆風の中の柱は、爆心から外へ倒れる。
	StrikePillarsOutward([&](const CAPSULE& body) { return CollisionSphereCapsule({ center, radius }, body).Hit; }, damage, center);
	return hits;
}

XMFLOAT4 Arm::GetColor(bool active) const
{
	return active ? HOLD_COLOR : m_ArmorColor;
}

void Arm::DrawPiece(int model, VEC3 start, VEC3 end, float sourceLength, float thickness, const XMFLOAT4& color, float roll,
	const VEC3& down) const
{
	const TENTACLE_PIECE_AXES axes = ArmCalcRollAxes(TentacleCalcPieceAxes(start, end, down), roll);
	const VEC3 x = Vec3Scale(axes.X, thickness);
	const VEC3 y = Vec3Scale(axes.Y, Vec3Length(Vec3Sub(end, start)) / sourceLength);
	const VEC3 z = Vec3Scale(axes.Z, thickness);
	ModelDrawTinted(model, { start.X, start.Y, start.Z }, { x.X, x.Y, x.Z }, { y.X, y.Y, y.Z }, { z.X, z.Y, z.Z }, color);
}

VEC3 Arm::DrawAlong(int model, const VEC3& start, const VEC3& direction, float sourceLength, float scale,
	const XMFLOAT4& color, float roll) const
{
	const VEC3 end = Vec3Add(start, Vec3Scale(direction, sourceLength * scale));
	if (model >= 0) DrawPiece(model, start, end, sourceLength, scale, color, roll);
	else ShapeDrawCylinder({ start.X, start.Y, start.Z }, { end.X, end.Y, end.Z }, STUB_RADIUS, color);
	return end;
}

void Arm::DrawRangeRing(const VEC3& center, float radius, const XMFLOAT4& color) const
{
	for (int i = 0; i < RANGE_RING_POINTS; ++i) {
		const float angle = XM_2PI * i / RANGE_RING_POINTS;
		ShapeDrawSphere({ center.X + sinf(angle) * radius, center.Y, center.Z + cosf(angle) * radius }, RANGE_RING_RADIUS, color);
	}
}

int Arm::LoadModel(const char* path) const
{
	return ModelLoad(path, GetHand() == 1, "armor");
}

void Arm::Rumble(float smallMotor, float largeMotor, float seconds) const
{
	const int device = GetPlayer().GetDevice();
	PadRumble(device == VERSUS_DEVICE_COMBINED ? 0 : device, smallMotor, largeMotor, seconds);
}

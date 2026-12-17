#include "game/arm_hammer.h"
#include "audio/se.h"
#include "game/fightermanager.h"
#include "game/fighter.h"
#include "game/camera.h"
#include "core/gametime.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "render/shape.h"

// 調整用の値
// 耐久の減る量は physics/armcostcalc の表のハンマーの行（弱：単押し、強：衝撃波、そのほか：空中の跳ね）。
static constexpr ARM_COST_ROW COST_ROW = ARM_COST_ROW_HAMMER;
static constexpr float CAMERA_ASSIST = 0.6f; // 中間ロックの強さ（0〜1。ソフトロックの相手へカメラを寄せる）
// 地上の単押しは2段をくり返す：1段目は腕の側の斜め上から、2段目は反対の斜め上から叩く。
static constexpr int COMBO_STEPS = 2;
static constexpr float COMBO_WINDOW = 0.35f; // 休みが終わってから、次の段の単押しを受け付ける秒数（休みの間も受け付ける）。
static constexpr float TAP_SECONDS[] = { 0.3f, 0.1f, 0.25f }; // 地上の単押し：振りかぶり・叩き・休み（2段とも同じ）
static constexpr float WAVE_SECONDS[] = { 0.9f, 0.1f, 0.4f }; // 長押し：ため・叩き・休み
static constexpr float TAP_CLIP_SECONDS[] = { 8.0f / 24.0f, 3.0f / 24.0f, 7.0f / 24.0f }; // 単押しのクリップの区切り（hammer_swing_a・hammer_swing_b）
static constexpr float SWING_YAW = XMConvertToRadians(30.0f); // 斜めに振る、正面からの左右の角度（振り始めは反対へ、叩くのはこちらへ）。
static constexpr float TAP_DAMAGE = 9.0f * ARM_MELEE_DAMAGE_SCALE; // ダメージには近接の倍率（arm.h）を掛ける（吹っ飛ばしの強さには掛けない）
static constexpr float TAP_POWER = 1.7f;
static constexpr float TAP_UP = 0.8f; // 叩いた相手を、振り抜く斜めの向きへ飛ばすときに足す上向きの量。
static constexpr float WAVE_CLIP_SECONDS[] = { 22.0f / 24.0f, 4.0f / 24.0f, 14.0f / 24.0f }; // 長押しのクリップの区切り（hammer_slam）
static constexpr float AIR_TAP_SECONDS[] = { 0.25f, 0.1f, 0.3f }; // 空中の単押し：短いため・叩き・休み
static constexpr float AIR_TAP_CLIP_SECONDS[] = { 7.0f / 24.0f, 3.0f / 24.0f, 10.0f / 24.0f }; // 空中の跳ね
static constexpr float HOP_HEIGHT = 6.0f; // 空中の単押しで上へ跳ねる高さ（場外から戻る）。
static constexpr float HOP_SIDE = 3.5f; // 跳ねる間に、移動の入力の向きへ進む距離。
static constexpr float HOP_SECONDS = 0.3f; // 跳ね上がるのにかける秒数。
static constexpr float MOVE_SCALE = 0.5f;
static constexpr float IMPACT_FORWARD = 1.6f; // 足元から叩く所までの前への距離。
static constexpr float IMPACT_HEIGHT = 0.6f; // 叩く所の足元からの高さ。
static constexpr float IMPACT_RADIUS = 1.0f;
static constexpr float IMPACT_DAMAGE = 18.0f * ARM_MELEE_DAMAGE_SCALE;
static constexpr float IMPACT_POWER = 2.8f;
static constexpr float IMPACT_UP = 1.25f; // 外への水平の単位方向に足す上向きの量。
static constexpr float WAVE_HEIGHT = 0.3f; // 衝撃波の中心の足元からの高さ。
static constexpr float WAVE_SHAKE = 0.5f; // 衝撃波を出した人の画面の揺れ（当たった人は当たりの揺れ）
static constexpr float WAVE_RADIUS = 4.5f;
static constexpr float WAVE_HALF_HEIGHT = 1.0f; // 衝撃波の中心から上下それぞれに届く幅（横は広く、縦は薄い）。
static constexpr float WAVE_DAMAGE = 18.0f * ARM_MELEE_DAMAGE_SCALE;
static constexpr float WAVE_POWER = 2.4f;
static constexpr float WAVE_UP = 0.8f;
static constexpr float RANGE_SHOW_SECONDS = 0.2f; // 当たる範囲を見せる秒数。
static constexpr float RAISE_PITCH = XMConvertToRadians(60.0f);
static constexpr float SLAM_PITCH = XMConvertToRadians(-30.0f);
static constexpr float CARRY_PITCH = XMConvertToRadians(25.0f); // 待機のときのハンマーの上下の向き。
static constexpr float STRAIGHTEN_SECONDS = 0.1f;
static constexpr float MODEL_SCALE = 0.08f * Arm::MODEL_SIZE;
static constexpr float ARM_LENGTH = 19.250364f; // arm_shield_base の長さ（cm）。
static constexpr float HEAD_LENGTH = 32.5f; // arm_hammer_head の長さ（cm）。
static constexpr XMFLOAT4 RANGE_COLOR{ 1.0f, 0.9f, 0.3f, 1.0f };
static constexpr float HIT_RUMBLE_SMALL = 1.0f;
static constexpr float HIT_RUMBLE_LARGE = 1.0f;
static constexpr float HIT_RUMBLE_SECONDS = 0.35f;

enum HAMMER_PHASE { HAMMER_CHARGE, HAMMER_SLAM, HAMMER_RECOVER, HAMMER_PHASE_COUNT };

HammerArm::HammerArm(int hand, const ARM_LINKS& links) : Arm(hand, links)
{
	m_ArmModel = LoadModel("assets/models/arm_shield_base.obj");
	m_HeadModel = LoadModel("assets/models/arm_hammer_head.obj");
	Reset();
}

void HammerArm::DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3& tip, float size) const
{
	const float scale = MODEL_SCALE * size;
	const XMFLOAT4 color = GetColor(false);
	const VEC3 wrist = DrawAlong(m_ArmModel, shoulder, dir, ARM_LENGTH, scale, color);
	DrawAlong(m_HeadModel, wrist, tip, HEAD_LENGTH, scale, color);
}

// 今の動作の、段階ごとの秒数の並びを返す。
const float* HammerArm::GetSeconds() const
{
	return m_Wave ? WAVE_SECONDS : (m_AirTap ? AIR_TAP_SECONDS : TAP_SECONDS);
}

// 跳ねるために止めていた体の計算を、ふつうに戻す。
void HammerArm::StopHop()
{
	if (!m_Hopping) return;
	m_Hopping = false;
	m_Rise.Reset();
	GetPlayer().SetPulled(false);
}

// 空中の単押し：振った瞬間に上へ跳ねる。水平の速度しか体に伝わらないので、自分で体を動かす。
void HammerArm::StartHop()
{
	if (GetPlayer().IsOnGround() || GetPlayer().IsPulled()) return;
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	const ACTION_AXIS move = GetPlayer().GetMoveInput();
	const float yaw = GetCamera().GetYaw();
	const VEC3 offset{ (cosf(yaw) * move.X + sinf(yaw) * move.Y) * HOP_SIDE, HOP_HEIGHT, (-sinf(yaw) * move.X + cosf(yaw) * move.Y) * HOP_SIDE };
	m_Rise.Start({ feet.x, feet.y, feet.z }, offset, HOP_SECONDS, true);
	m_Hopping = true;
	GetPlayer().SetPulled(true);
	// 場外（浮島の外か上面より下）からの跳ねは、腕で戻る音。
	const STAGE& stage = GetStage().GetStage();
	if (feet.y < stage.TopY || !StageCalcIsOnPlatform(stage, feet.x, feet.z)) PlaySe(SE_MOVE_RECOVER);
}

void HammerArm::Reset()
{
	// 長押しでためている間（まだ離していない）に被弾などで止められたときは、出していないので減らさない。
	if (!m_Phase.IsIdle() && !m_Phase.IsHeld() && !m_UseConsumed) ConsumeDurability(GetCost(COST_ROW, m_Wave ? ARM_COST_HOLD_MISS : ARM_COST_TAP_MISS));
	m_UseConsumed = true;
	StopHop();
	m_WindSe.Stop();
	m_Phase.Reset();
	m_Combo.Reset();
	m_TapStep = 0;
	m_Straighten = 0.0f;
	m_RangeSeconds = 0.0f;
}

void HammerArm::Impact()
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	m_RangeRadius = m_Wave ? WAVE_RADIUS : IMPACT_RADIUS;
	m_RangeCenter = m_Wave ? VEC3{ feet.x, feet.y + WAVE_HEIGHT, feet.z }
		: Vec3Add({ feet.x, feet.y + IMPACT_HEIGHT, feet.z }, Vec3Scale(GetStrikeDirection(m_Direction), IMPACT_FORWARD));
	m_RangeSeconds = RANGE_SHOW_SECONDS;
	bool hit = false;
	bool affected = false;
	// 衝撃波は地面を這う薄い円柱にし、高台の上など縦に離れた相手には届かない。
	const auto inside = [&](const CAPSULE& body) {
		return m_Wave ? AreaCalcInSector(m_RangeCenter, m_Direction, 0.0f, m_RangeRadius, XM_PI, WAVE_HALF_HEIGHT, body)
			: CollisionSphereCapsule({ m_RangeCenter, m_RangeRadius }, body).Hit;
	};
	const float damage = m_Wave ? WAVE_DAMAGE : (m_AirTap ? IMPACT_DAMAGE : TAP_DAMAGE);
	const float power = m_Wave ? WAVE_POWER : (m_AirTap ? IMPACT_POWER : TAP_POWER);
	// 当たり判定の表示（見た目だけ）
	if (m_Wave) GetFighters().ShowHitSector(m_RangeCenter, m_Direction, 0.0f, m_RangeRadius, XM_PI, WAVE_HALF_HEIGHT);
	else GetFighters().ShowHitSphere({ m_RangeCenter, m_RangeRadius });
	StrikePillars(inside, damage, m_Direction);
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		if (!target.Available || !inside(target.Body)) continue;
		// 衝撃波はまわりへ押し出し、空中の単押しは叩いた向きへ、地上の単押しは振り抜く斜めの向きへ飛ばす。
		const VEC3 launch = m_Wave ? AreaCalcRadialDirection(m_RangeCenter, target.Body, WAVE_UP, m_Direction)
			: (m_AirTap ? AreaCalcLaunchDirection(m_Direction, IMPACT_UP) : AreaCalcLaunchDirection(AreaCalcRotateYaw(m_Direction, GetSwingYaw(true)), TAP_UP));
		if (GetFighters().Launch(i, GetSlot(), launch, damage, power)) affected = true;
		const float stunSeconds = TuningCalcValue(GetTuning(), TUNING_HAMMER_STUN);
		if (m_Wave && stunSeconds > 0.0f && GetFighters().ApplyStatus(i, GetSlot(), STATUS_STUN, stunSeconds, 0.0f)) affected = true;
		hit = true;
	}
	if (affected && !m_UseConsumed) {
		ConsumeDurability(GetCost(COST_ROW, m_Wave ? ARM_COST_HOLD_HIT : ARM_COST_TAP_HIT));
		m_UseConsumed = true;
	}
	if (hit) Rumble(HIT_RUMBLE_SMALL, HIT_RUMBLE_LARGE, HIT_RUMBLE_SECONDS);
	// 当たった音（叩いた所で鳴らす）と、単押しの空振り。
	if (hit) SePlayAt(m_Wave ? SE_HAMMER_WAVE_HIT : SE_HAMMER_HIT, m_RangeCenter, GetSlot());
	else if (!m_Wave) PlaySe(SE_HAMMER_SWING);
	// 衝撃波は地面に輪と土ぼこりを広げて画面を揺らし、地上の単押しは叩いた所に土ぼこり（見た目だけ）。
	const VEC3 ground{ m_RangeCenter.X, feet.y + 0.05f, m_RangeCenter.Z };
	if (m_Wave) {
		GetFighters().SpawnEffect(EFFECT_SHOCK_RING, ground, { 0.0f, 1.0f, 0.0f });
		GetFighters().SpawnEffect(EFFECT_DUST_RING_LARGE, ground, { 0.0f, 1.0f, 0.0f });
		GetFighters().AddShake(GetSlot(), WAVE_SHAKE);
	}
	else if (!m_AirTap) GetFighters().SpawnEffect(EFFECT_DUST_RING, ground, { 0.0f, 1.0f, 0.0f });
}

void HammerArm::Update(const ARM_INPUT& input)
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	if (GetPlayer().DidRespawn()) Reset();
	m_Combo.Step(dt);
	// 地上の単押しの休みの間に単押しされたら、休みを切り上げて次の段を出す。
	if (input.Tap && CanTakeTap() && m_Phase.GetPhase() == HAMMER_RECOVER) {
		if (!m_UseConsumed) ConsumeDurability(GetCost(COST_ROW, ARM_COST_TAP_MISS));
		m_Phase.Reset();
	}
	// 長押しは離すか時間切れになるまで構え、そのフレームで叩く。
	if (m_Phase.IsIdle() && (input.Tap || input.HoldStarted)) {
		m_Wave = !input.Tap;
		// 空中の単押しは、ためを短くして、振った瞬間に上へ跳ねる。
		m_AirTap = !m_Wave && !GetPlayer().IsOnGround();
		// 地上の単押しは受付の間なら次の段（2段をくり返す）。空中の単押しと長押しは段を切る。
		if (m_Wave || m_AirTap) {
			m_Combo.Reset();
			m_TapStep = 0;
		}
		else m_TapStep = m_Combo.Start(COMBO_STEPS);
		m_UseConsumed = false;
		m_Direction = GetAim(false);
		m_Phase.Start(HAMMER_CHARGE);
		m_Phase.SetHeld(m_Wave);
		if (m_Wave) m_WindSe.PlayAt(SE_ARM_WIND, GetShoulder(), GetSlot(), 0.52f);
		else PlaySe(SE_HAMMER_RAISE, 0.52f);
	}
	else if (input.HoldTriggered && m_Wave) m_Phase.Release();
	// ためている間にボタンを受け付けなくなった（もう片手の技など）ときは、出さずにやめる。
	else if (!input.Pressed && m_Phase.IsHeld()) {
		m_Phase.Reset();
		PlaySe(SE_ARM_ABORT);
	}
	if (!m_Phase.IsHeld()) m_WindSe.Stop();
	// ためている間は狙いを追い続け、叩く瞬間の向き（ロックオン中は相手の方）に叩く。
	if (m_Phase.GetPhase() == HAMMER_CHARGE) m_Direction = GetAim(false);
	const ARM_PHASE_STEP step = m_Phase.Step(input.HoldStarted ? 0.0f : dt, GetSeconds(), HAMMER_PHASE_COUNT);
	if (step.Filled) {
		m_WindSe.Stop();
		PlaySe(SE_ARM_CHARGED);
	}
	if (step.Entered == HAMMER_RECOVER && !m_Wave && !m_AirTap) m_Combo.Open(TAP_SECONDS[HAMMER_RECOVER] + COMBO_WINDOW);
	if (step.Entered == HAMMER_SLAM) {
		m_Direction = GetAim(false);
		if (m_AirTap) {
			ConsumeDurability(GetCost(COST_ROW, ARM_COST_EXTRA));
			m_UseConsumed = true;
			StartHop();
			PlaySe(SE_HAMMER_BOUNCE);
		}
		Impact();
		PlaySe(m_Wave ? SE_HAMMER_GROUND : SE_HAMMER_TAP);
		if (m_Wave) PlaySe(SE_HAMMER_TABLE, 0.35f);
	}
	if (m_Hopping) {
		if (!m_Phase.IsIdle() && m_Rise.IsActive()) {
			const VEC3 next = m_Rise.Step(dt);
			GetPlayer().SetPosition({ next.X, next.Y, next.Z });
		}
		else StopHop();
	}
	m_RangeSeconds = fmaxf(0.0f, m_RangeSeconds - dt);
	if (step.Finished && !m_UseConsumed) {
		ConsumeDurability(GetCost(COST_ROW, m_Wave ? ARM_COST_HOLD_MISS : ARM_COST_TAP_MISS));
		m_UseConsumed = true;
	}
	const float speed = dt / STRAIGHTEN_SECONDS;
	m_Straighten = m_Phase.IsIdle() ? fmaxf(0.0f, m_Straighten - speed) : fminf(1.0f, m_Straighten + speed);
}

void HammerArm::Draw()
{
	const bool charging = m_Phase.GetPhase() == HAMMER_CHARGE;
	const float pitch = charging ? RAISE_PITCH : SLAM_PITCH;
	// 地上の単押しは、斜め上から振りかぶって反対の斜め下へ叩く。
	const VEC3 swing = (m_Wave || m_AirTap) ? m_Direction : AreaCalcRotateYaw(m_Direction, GetSwingYaw(!charging));
	const VEC3 aim = ArmCalcPitchDirection(swing, pitch);
	VEC3 armDirection = ArmCalcBlendDirection(GetRestDirection(), aim, m_Straighten);
	VEC3 headDirection = ArmCalcBlendDirection(ArmCalcPitchDirection(GetForward(), CARRY_PITCH), aim, m_Straighten);
	BlendClipPose(armDirection, headDirection);
	const XMFLOAT4 color = GetColor(!m_Phase.IsIdle());
	const float scale = MODEL_SCALE * GetDrawScale();
	const VEC3 hand = DrawAlong(m_ArmModel, GetDrawShoulder(), armDirection, ARM_LENGTH, scale, color);
	DrawAlong(m_HeadModel, hand, headDirection, HEAD_LENGTH, scale, color);
	if (m_RangeSeconds > 0.0f) DrawRangeRing(m_RangeCenter, m_RangeRadius, RANGE_COLOR);
}

float HammerArm::GetCameraAssist() const
{
	return CAMERA_ASSIST;
}

bool HammerArm::IsActive() const
{
	return !m_Phase.IsIdle();
}

ARM_BODY_CLIP HammerArm::GetBodyClip() const
{
	ARM_BODY_CLIP clip;
	if (m_Phase.IsIdle()) return clip;
	clip.Active = true;
	clip.Kind = m_Wave ? ATTACK_CLIP::HammerSlam
		: (m_AirTap ? ATTACK_CLIP::HammerHop : (m_TapStep == 0 ? ATTACK_CLIP::HammerSwingA : ATTACK_CLIP::HammerSwingB));
	clip.FullBody = m_Wave || m_AirTap;
	clip.Time = ArmCalcClipTime(m_Phase.GetPhase(), m_Phase.GetTime(), GetSeconds(),
		m_Wave ? WAVE_CLIP_SECONDS : (m_AirTap ? AIR_TAP_CLIP_SECONDS : TAP_CLIP_SECONDS));
	return clip;
}

bool HammerArm::CanTakeTap() const
{
	return m_Phase.IsIdle() || (!m_Wave && !m_AirTap && m_Phase.GetPhase() == HAMMER_RECOVER && m_Combo.IsOpen());
}

// 地上の単押しの、正面からの左右の角度（end：true なら叩く側、false なら振りかぶる側）。
// 1段目は腕の側の上から反対へ、2段目は反対の上から腕の側へ振る。左右の向きは AreaCalcRotateYaw と同じ（プラスで右）。
float HammerArm::GetSwingYaw(bool end) const
{
	const float handSide = GetHand() == 0 ? -1.0f : 1.0f;
	const float start = m_TapStep == 0 ? handSide : -handSide;
	return (end ? -start : start) * SWING_YAW;
}

bool HammerArm::IsHolding() const
{
	return false;
}

ARM_HOLD_TIMING HammerArm::GetHoldTiming() const
{
	return { WAVE_SECONDS[HAMMER_CHARGE] };
}

float HammerArm::GetMoveScale() const
{
	return m_Phase.IsIdle() ? 1.0f : MOVE_SCALE;
}

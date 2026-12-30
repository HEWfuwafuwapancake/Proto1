#include "game/arm_missile.h"
#include "audio/se.h"
#include "game/fightermanager.h"
#include "game/fighter.h"
#include "game/stage.h"
#include "core/gametime.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "render/shape.h"

// 調整用の値
// 耐久：撃つたびに SHOT_COST を「腕の耐久の持ち」の倍率で割った量を減らし、腕を撃つ回は残りを全部使う（6発で使い切る）。
// 減る量の表（physics/armcostcalc）のミサイルの行は使わない（オプションでは変えられない）。
static constexpr int SHOT_COST = 16; // 指1本ぶんの減る量（等倍）
static constexpr int EMPTY_COST = ARM_COST_MAX * 8; // 腕を撃つ回に渡す量（持ちの倍率 ×0.5〜×2 で割っても残りを全部使う）
// 時間：撃つ（10フレーム）→ 次に撃てるまで（4フレーム）。長押しは構えて待ち、離した瞬間に撃つ。
enum MISSILE_PHASE { MISSILE_AIM, MISSILE_FIRE, MISSILE_COOL, MISSILE_PHASE_COUNT };
static constexpr float PHASE_SECONDS[MISSILE_PHASE_COUNT] = { 0.0f, 10.0f / 60.0f, 4.0f / 60.0f };
static constexpr float TAP_MOVE_SCALE = 0.8f; // 単押しで撃つ間の歩く速さの倍率
// 弾：1秒に20m、1秒に360°曲がる（2026-12-07 に速さ・曲がる速さを2倍）。敵か浮島・高台に当たるか、2秒で爆発する。
// 当たりは半径0.3を進む向きの前後へ0.3ずつ伸ばす（球の長さ0.6を、見た目と合わせて2倍の1.2に）。
static constexpr PROJECTILE_PARAMS SHOT_PARAMS{ 0.3f, 0.0f, 2.0f, XM_2PI, false, 0.3f };
static constexpr float SHOT_SPEED = 20.0f; // 弾の速さ（2026-12-07 に 10 から2倍）
static constexpr float FIRE_UP_ANGLE = XMConvertToRadians(45.0f); // 撃つ向きの上向きの角度
static constexpr float FIRE_OUT_ANGLE = XMConvertToRadians(30.0f); // 撃つ向きを腕の側へ開く角度
static constexpr float FIRE_SPREAD_ANGLE = XMConvertToRadians(8.0f); // 何発かまとめて撃つときの、1発ごとの左右のずらし
// 爆発：指は小さく、腕は中くらい。吹っ飛ばす強さは、浮島の中央から指は150%・腕は100%で場外まで飛ぶ値。
static constexpr float FINGER_BLAST_RADIUS = 0.5f;
static constexpr float BLAST_SHAKE = 0.4f; // 爆発で、撃った人の画面を揺らす強さ（当たった人は当たりの揺れ）
static constexpr float FINGER_DAMAGE = 6.0f;
static constexpr float FINGER_POWER = 1.6f;
static constexpr float FINGER_BASE_SCALE = 0.2f; // 0% でも飛ぶ速さの倍率（1発ずつ当て続けて運べないよう、場外にできるかを % 頼みにする。2026-12-11）
static constexpr float FINGER_MAX_HITSTUN = 0.1f; // 指の弾で何もできない秒数の上限（次の弾までに動ける）
static constexpr float ARM_BLAST_RADIUS = 1.5f;
static constexpr float ARM_DAMAGE = 10.0f;
static constexpr float ARM_POWER = 2.1f;
static constexpr float ARM_BASE_SCALE = 1.0f; // 腕の弾の、0% でも飛ぶ速さの倍率（腕の弾は強めのまま。2026-12-11）
static constexpr float BLAST_UP = 0.5f; // 爆心から外への水平の向きに足す上向きの量
// 振動（撃った瞬間）
static constexpr float TAP_RUMBLE = 0.4f;
static constexpr float TAP_RUMBLE_SECONDS = 0.1f;
static constexpr float HOLD_RUMBLE = 0.7f;
static constexpr float HOLD_RUMBLE_SECONDS = 0.2f;
static constexpr float MUZZLE_BLEND_SECONDS = 0.12f; // 指先から出た弾の見た目が、計算の軌道へ寄る速さ（短いほど早く合流する）
// 見た目（仮の形。長さはメカの大きさで、キャラの大きさの倍率を掛ける）
static constexpr float UPPER_LENGTH = 0.64f; // 肩からひじ（腕・指・弾の長さは、見やすいよう 2026-12-07 に長さ方向だけ2倍にした）
static constexpr float FORE_LENGTH = 0.6f; // ひじから手首
static constexpr float ARM_WIDTH = 0.11f;
static constexpr float JOINT_RADIUS = 0.075f; // 肩・ひじ・手首の球
static constexpr float FINGER_LENGTH = 0.28f;
static constexpr float FINGER_WIDTH = 0.035f;
static constexpr float FINGER_GAP = 0.04f; // 指の並びの間隔
static constexpr float AIM_PITCH = XMConvertToRadians(30.0f); // 構えて撃つ間の腕の上向きの角度
static constexpr float STRAIGHTEN_SECONDS = 0.1f;
static constexpr float FINGER_SHOT_LENGTH = 0.7f; // 飛んでいる指の弾の長さ
static constexpr float FINGER_SHOT_WIDTH = 0.1f;
static constexpr float ARM_SHOT_LENGTH = 1.2f; // 飛んでいる腕の弾の長さ
static constexpr float ARM_SHOT_WIDTH = 0.18f;
static constexpr float FLAME_RADIUS = 0.07f; // 弾の後ろの炎
static constexpr float BLAST_SECONDS = 0.25f; // 爆発を見せる秒数
static constexpr XMFLOAT4 JOINT_COLOR{ 0.14f, 0.16f, 0.23f, 1.0f };
static constexpr XMFLOAT4 FINGER_SHOT_COLOR{ 0.8f, 0.8f, 0.85f, 1.0f };
static constexpr XMFLOAT4 ARM_SHOT_COLOR = ARM_CAPSULE_COLORS[ARM_TYPE_MISSILE];
static constexpr XMFLOAT4 FLAME_COLOR{ 1.0f, 0.6f, 0.15f, 1.0f };
static constexpr XMFLOAT4 BLAST_COLOR{ 1.0f, 0.5f, 0.1f, 0.7f };
static constexpr float SHOT_AIM_CLIP_SECONDS = 6.0f / 24.0f; // 射撃のクリップの、構え終わるまで（gunlance_shot を使い回す）
static constexpr float SHOT_RECOIL_CLIP_SECONDS = 8.0f / 24.0f; // 射撃のクリップの、反動の長さ

static XMFLOAT3 ToFloat3(const VEC3& v)
{
	return { v.X, v.Y, v.Z };
}

void MissileArm::DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3&, float size) const
{
	const float scale = size;
	const XMFLOAT4 color = GetColor(false);
	ShapeDrawSphere(ToFloat3(shoulder), JOINT_RADIUS * scale, JOINT_COLOR);
	const VEC3 elbow = Vec3Add(shoulder, Vec3Scale(dir, UPPER_LENGTH * scale));
	const VEC3 wrist = Vec3Add(elbow, Vec3Scale(dir, FORE_LENGTH * scale));
	ShapeDrawBoxAlong(ToFloat3(shoulder), ToFloat3(elbow), ARM_WIDTH * scale, ARM_WIDTH * scale, color);
	ShapeDrawBoxAlong(ToFloat3(elbow), ToFloat3(wrist), ARM_WIDTH * scale, ARM_WIDTH * scale, color);
	ShapeDrawSphere(ToFloat3(elbow), JOINT_RADIUS * scale, JOINT_COLOR);
	ShapeDrawSphere(ToFloat3(wrist), JOINT_RADIUS * scale, JOINT_COLOR);
	// 指は手首の先に横に並べる。
	VEC3 side{ dir.Z, 0.0f, -dir.X };
	const float sideLength = Vec3Length(side);
	side = sideLength > 0.001f ? Vec3Scale(side, 1.0f / sideLength) : VEC3{ 1, 0, 0 };
	const float handSide = GetHand() == 0 ? 1.0f : -1.0f; // 小指を体の外側に置く
	for (int k = 0; k < MISSILE_FINGER_COUNT; ++k) {
		const VEC3 base = Vec3Add(wrist, Vec3Scale(side, (k - 2) * FINGER_GAP * handSide * scale));
		const VEC3 tip = Vec3Add(base, Vec3Scale(dir, FINGER_LENGTH * scale));
		ShapeDrawBoxAlong(ToFloat3(base), ToFloat3(tip), FINGER_WIDTH * scale, FINGER_WIDTH * scale, FINGER_SHOT_COLOR);
	}
}

MissileArm::MissileArm(int hand, const ARM_LINKS& links) : Arm(hand, links)
{
	Reset();
}

void MissileArm::Reset()
{
	StopAction();
	m_FingersLeft = MISSILE_FINGER_COUNT;
	m_ArmFired = false;
	m_Straighten = 0.0f;
	ClearLeftover();
}

// 撃つ動きをやめる。腕を撃ったあとなら、次に装備したときのために指と腕を戻す。
void MissileArm::StopAction()
{
	m_Phase.Reset();
	m_Hold = false;
	if (m_ArmFired) {
		m_ArmFired = false;
		m_FingersLeft = MISSILE_FINGER_COUNT;
	}
}

void MissileArm::Interrupt()
{
	StopAction();
	StepEffects(fmaxf(0.0f, GameTimeGetDeltaTime()));
}

void MissileArm::Unequip()
{
	StopAction();
	m_FingersLeft = MISSILE_FINGER_COUNT;
	m_Straighten = 0.0f;
}

void MissileArm::UpdateLeftover()
{
	StepEffects(fmaxf(0.0f, GameTimeGetDeltaTime()));
}

void MissileArm::ClearLeftover()
{
	m_Shots.Reset();
	m_WarnCooldown = 0.0f;
	m_FlySe.Stop();
	for (bool& isArm : m_ShotIsArm) isArm = false;
	for (BLAST& blast : m_Blasts) blast.Seconds = 0.0f;
}

// ロックオン中はその相手。いなければ（フリーカメラなど）、撃った瞬間にいちばん近い相手。
int MissileArm::PickTarget() const
{
	const int locked = GetAimTarget();
	if (locked >= 0) return locked;
	const VEC3 shoulder = GetShoulder();
	int nearest = -1;
	float nearestDistance = 0.0f;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetTarget(i, GetSlot());
		if (!target.Available) continue;
		const VEC3 center = Vec3Scale(Vec3Add(target.Body.Start, target.Body.End), 0.5f);
		const float distance = Vec3Length(Vec3Sub(center, shoulder));
		if (nearest < 0 || distance < nearestDistance) {
			nearest = i;
			nearestDistance = distance;
		}
	}
	return nearest;
}

// 狙いの水平の向きから、腕の側へ開いて斜め上へ（何発かまとめて撃つときは、ここから左右へずらす）。
VEC3 MissileArm::GetFireDirection() const
{
	const float side = GetHand() == 0 ? -1.0f : 1.0f;
	return AreaCalcRotateYaw(GetAim(false), side * FIRE_OUT_ANGLE);
}

void MissileArm::FireVolley(bool all)
{
	const int pressCost = TuningCalcDurabilityCost(SHOT_COST, GetTuning());
	const MISSILE_VOLLEY volley = MissileCalcVolley(m_FingersLeft, GetDurability(), pressCost, SHOT_COST, all);
	const int count = volley.Fingers + (volley.Arm ? 1 : 0);
	const int target = PickTarget();
	const VEC3 flat = GetFireDirection();
	// 弾はすぐ出るので、腕も撃つ瞬間に前へそろえ、見た目は指先から出す（当たりの計算は今まで通り肩から）。
	m_Straighten = 1.0f;
	const float reach = (UPPER_LENGTH + FORE_LENGTH + FINGER_LENGTH) * GetDrawScale();
	const VEC3 muzzle = Vec3Add(GetDrawShoulder(), Vec3Scale(GetArmDirection(), reach));
	for (int k = 0; k < count; ++k) {
		const float spread = (static_cast<float>(k) - (count - 1) * 0.5f) * FIRE_SPREAD_ANGLE;
		const VEC3 direction = ArmCalcPitchDirection(AreaCalcRotateYaw(flat, spread), FIRE_UP_ANGLE);
		const int index = m_Shots.Fire(GetShoulder(), Vec3Scale(direction, SHOT_SPEED), target, SHOT_PARAMS);
		if (index < 0) continue;
		m_ShotIsArm[index] = volley.Arm && k == count - 1;
		m_ShotOffsets[index] = Vec3Sub(muzzle, GetShoulder());
	}
	m_FingersLeft -= volley.Fingers;
	if (volley.Arm) {
		m_ArmFired = true;
		ConsumeDurability(EMPTY_COST);
	}
	else ConsumeDurability(SHOT_COST);
	// 撃った所に小さな煙（見た目だけ）。
	if (count > 0) GetFighters().SpawnEffect(EFFECT_MUZZLE_SMOKE, muzzle, ArmCalcPitchDirection(flat, FIRE_UP_ANGLE));
	if (all) Rumble(HOLD_RUMBLE, HOLD_RUMBLE, HOLD_RUMBLE_SECONDS);
	else Rumble(TAP_RUMBLE, TAP_RUMBLE, TAP_RUMBLE_SECONDS);
	PlaySe(count > 1 ? SE_MISSILE_VOLLEY : volley.Arm ? SE_MISSILE_ARM : SE_MISSILE_FIRE);
	if (count > 0 && target < 0) PlaySe(SE_MISSILE_EMPTY); // 撃つ相手がいない（まっすぐ飛ぶ）
}

void MissileArm::AddBlast(const VEC3& position, float radius)
{
	// 空きがなければ、いちばん古い（残りの短い）爆発に上書きする。
	int slot = 0;
	for (int i = 1; i < BLAST_MAX; ++i) {
		if (m_Blasts[i].Seconds < m_Blasts[slot].Seconds) slot = i;
	}
	m_Blasts[slot] = { position, radius, BLAST_SECONDS };
	// 今の爆発の球に、火の玉・白い煙・破片を足し、撃った人の画面を揺らす（見た目だけ）。
	GetFighters().SpawnEffect(EFFECT_EXPLOSION_FIRE, position, { 0.0f, 1.0f, 0.0f });
	GetFighters().SpawnEffect(EFFECT_EXPLOSION_SMOKE, position, { 0.0f, 1.0f, 0.0f });
	GetFighters().SpawnEffect(EFFECT_ARM_DEBRIS, position, { 0.0f, 1.0f, 0.0f });
	GetFighters().AddShake(GetSlot(), BLAST_SHAKE);
}

// 弾を進め、敵・浮島・高台に当たった弾と寿命が来た弾をその場で爆発させる。
void MissileArm::StepEffects(float dt)
{
	for (BLAST& blast : m_Blasts) blast.Seconds -= dt;
	for (VEC3& offset : m_ShotOffsets) offset = Vec3Scale(offset, fmaxf(0.0f, 1.0f - dt / MUZZLE_BLEND_SECONDS));
	// 飛んでいる弾があれば、その音をくり返し鳴らして弾についていかせる。なければ止める。
	int flying = -1;
	for (int i = 0; i < PROJECTILE_MAX && flying < 0; ++i) {
		if (m_Shots.Get(i).Active) flying = i;
	}
	if (flying >= 0) m_FlySe.KeepAt(SE_MISSILE_FLY, m_Shots.Get(flying).Position, GetSlot());
	else m_FlySe.Stop();
	m_WarnCooldown = fmaxf(0.0f, m_WarnCooldown - dt);
	if (dt <= 0.0f || m_Shots.GetCount() == 0) return;
	// 追尾されているローカルのプレイヤーにだけ、接近を知らせる。
	for (int i = 0; i < PROJECTILE_MAX && m_WarnCooldown <= 0.0f; ++i) {
		const auto& shot = m_Shots.Get(i);
		if (!shot.Active || shot.Target < 0 || !SeIsListener(shot.Target)) continue;
		const VEC3 p = GetFighters().GetBodyPoint(shot.Target, 0.5f);
		const float x = p.X - shot.Position.X, y = p.Y - shot.Position.Y, z = p.Z - shot.Position.Z;
		if (x*x + y*y + z*z <= 7.0f * 7.0f) {
			SePlay(SE_MISSILE_NEAR, 0.47f);
			m_WarnCooldown = 1.0f;
		}
	}
	// 飛んでいる弾の後ろに煙の尾を残す（見た目だけ）。
	for (int i = 0; i < PROJECTILE_MAX; ++i) {
		if (m_Shots.Get(i).Active) GetFighters().SpawnEffect(EFFECT_TRAIL_SMOKE, Vec3Add(m_Shots.Get(i).Position, m_ShotOffsets[i]), { 0.0f, 1.0f, 0.0f });
	}
	// 当たり判定の表示（見た目だけ）
	for (int i = 0; i < PROJECTILE_MAX; ++i) {
		if (m_Shots.Get(i).Active) GetFighters().ShowHitCapsule(m_Shots.GetHitCapsule(i, SHOT_PARAMS));
	}
	TENTACLE_TARGET targets[FIGHTER_COUNT];
	for (int i = 0; i < FIGHTER_COUNT; ++i) targets[i] = GetFighters().GetTarget(i, GetSlot());
	PROJECTILE_EVENT events[PROJECTILE_MAX];
	const int count = m_Shots.Step(dt, targets, FIGHTER_COUNT, GetStage().GetStage(), SHOT_PARAMS, events, PROJECTILE_MAX);
	for (int e = 0; e < count; ++e) {
		const bool isArm = m_ShotIsArm[events[e].Index];
		// 同じフレームにいくつ爆発しても、音は1回だけ、最初の爆心で鳴らす（重なって大きくなりすぎないように）。
		if (e == 0) PlaySeAt(count > 1 ? SE_MISSILE_CLUSTER :
			events[e].Type == PROJECTILE_HIT_STAGE ? SE_MISSILE_TERRAIN : SE_MISSILE_EXPLODE, events[e].Position, events[e].Target);
		const float radius = isArm ? ARM_BLAST_RADIUS : FINGER_BLAST_RADIUS;
		Explode(events[e].Position, radius, isArm ? ARM_DAMAGE : FINGER_DAMAGE, isArm ? ARM_POWER : FINGER_POWER, BLAST_UP,
			nullptr, isArm ? FLT_MAX : FINGER_MAX_HITSTUN, isArm ? ARM_BASE_SCALE : FINGER_BASE_SCALE);
		AddBlast(events[e].Position, radius);
		m_ShotIsArm[events[e].Index] = false;
	}
}

void MissileArm::Update(const ARM_INPUT& input)
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	if (GetPlayer().DidRespawn()) Reset();
	// 単押しはすぐ撃つ。長押しは離すか時間切れになるまで構え、残りを全部撃つ。
	if (m_Phase.IsIdle() && (input.Tap || input.HoldStarted)) {
		m_Hold = !input.Tap;
		if (m_Hold) {
			m_Phase.Start(MISSILE_AIM);
			m_Phase.SetHeld(true);
			// ロックオンの音は鳴らさない（No.195）。
		}
		else {
			m_Phase.Start(MISSILE_FIRE);
			FireVolley(false);
		}
	}
	else if (input.HoldTriggered && m_Hold) m_Phase.Release();
	// 構えている間にボタンを受け付けなくなった（もう片手の技など）ときは、撃たずにやめる。
	else if (!input.Pressed && m_Phase.IsHeld()) StopAction();
	const ARM_PHASE_STEP step = m_Phase.Step(dt, PHASE_SECONDS, MISSILE_PHASE_COUNT);
	if (step.Entered == MISSILE_FIRE && m_Hold) FireVolley(true);
	if (step.Finished) StopAction();
	StepEffects(dt);
	const float speed = dt / STRAIGHTEN_SECONDS;
	m_Straighten = m_Phase.IsIdle() ? fmaxf(0.0f, m_Straighten - speed) : fminf(1.0f, m_Straighten + speed);
}

VEC3 MissileArm::GetArmDirection() const
{
	// 体のクリップにつられるのは待機のときだけ。撃つ間は、弾と指先がずれないよう撃つ向きにそろえる。
	VEC3 armDirection = GetRestDirection();
	VEC3 unusedWeapon = armDirection;
	BlendClipPose(armDirection, unusedWeapon);
	return ArmCalcBlendDirection(armDirection, ArmCalcPitchDirection(GetFireDirection(), AIM_PITCH), m_Straighten);
}

void MissileArm::Draw()
{
	const float scale = GetDrawScale();
	const VEC3 shoulder = GetDrawShoulder();
	const XMFLOAT4 color = GetColor(IsActive());
	ShapeDrawSphere(ToFloat3(shoulder), JOINT_RADIUS * scale, JOINT_COLOR);
	if (m_ArmFired) return; // 腕を撃ったあとは肩だけ残る
	const VEC3 armDirection = GetArmDirection();
	const VEC3 elbow = Vec3Add(shoulder, Vec3Scale(armDirection, UPPER_LENGTH * scale));
	const VEC3 wrist = Vec3Add(elbow, Vec3Scale(armDirection, FORE_LENGTH * scale));
	ShapeDrawBoxAlong(ToFloat3(shoulder), ToFloat3(elbow), ARM_WIDTH * scale, ARM_WIDTH * scale, color);
	ShapeDrawBoxAlong(ToFloat3(elbow), ToFloat3(wrist), ARM_WIDTH * scale, ARM_WIDTH * scale, color);
	ShapeDrawSphere(ToFloat3(elbow), JOINT_RADIUS * scale, JOINT_COLOR);
	ShapeDrawSphere(ToFloat3(wrist), JOINT_RADIUS * scale, JOINT_COLOR);
	// 指は手首の先に横に並べる（撃った指は描かない。小指から撃つ）。
	VEC3 side{ armDirection.Z, 0.0f, -armDirection.X };
	const float sideLength = Vec3Length(side);
	side = sideLength > 0.001f ? Vec3Scale(side, 1.0f / sideLength) : GetForward();
	const float handSide = GetHand() == 0 ? 1.0f : -1.0f; // 小指を体の外側に置く
	for (int k = MISSILE_FINGER_COUNT - m_FingersLeft; k < MISSILE_FINGER_COUNT; ++k) {
		const VEC3 base = Vec3Add(wrist, Vec3Scale(side, (k - 2) * FINGER_GAP * handSide * scale));
		const VEC3 tip = Vec3Add(base, Vec3Scale(armDirection, FINGER_LENGTH * scale));
		ShapeDrawBoxAlong(ToFloat3(base), ToFloat3(tip), FINGER_WIDTH * scale, FINGER_WIDTH * scale, FINGER_SHOT_COLOR);
	}
}

void MissileArm::DrawLeftover()
{
	for (int i = 0; i < PROJECTILE_MAX; ++i) {
		const PROJECTILE& shot = m_Shots.Get(i);
		if (!shot.Active) continue;
		const float speed = Vec3Length(shot.Velocity);
		const VEC3 direction = speed > 0.001f ? Vec3Scale(shot.Velocity, 1.0f / speed) : VEC3{ 0.0f, 1.0f, 0.0f };
		const bool isArm = m_ShotIsArm[i];
		const float half = (isArm ? ARM_SHOT_LENGTH : FINGER_SHOT_LENGTH) * 0.5f;
		const float width = isArm ? ARM_SHOT_WIDTH : FINGER_SHOT_WIDTH;
		const VEC3 center = Vec3Add(shot.Position, m_ShotOffsets[i]);
		const VEC3 tail = Vec3Sub(center, Vec3Scale(direction, half));
		const VEC3 head = Vec3Add(center, Vec3Scale(direction, half));
		ShapeDrawBoxAlong(ToFloat3(tail), ToFloat3(head), width, width, isArm ? ARM_SHOT_COLOR : FINGER_SHOT_COLOR);
		ShapeDrawSphere(ToFloat3(tail), FLAME_RADIUS * (isArm ? 1.6f : 1.0f), FLAME_COLOR);
	}
	for (const BLAST& blast : m_Blasts) {
		if (blast.Seconds <= 0.0f) continue;
		// 小さく出て広がりながら消える。
		const float rate = 1.0f - blast.Seconds / BLAST_SECONDS;
		XMFLOAT4 color = BLAST_COLOR;
		color.w *= 1.0f - rate * 0.6f;
		ShapeDrawSphere(ToFloat3(blast.Position), blast.Radius * (0.4f + 0.6f * rate), color);
	}
}

bool MissileArm::IsActive() const
{
	return !m_Phase.IsIdle();
}

bool MissileArm::IsHolding() const
{
	return false;
}

float MissileArm::GetMoveScale() const
{
	if (m_Phase.IsIdle()) return 1.0f;
	// 長押しで構えている間はふつうに歩ける（No.240）。撃つ瞬間だけ単押しと同じ速さにする。
	return m_Phase.GetPhase() == MISSILE_FIRE ? TAP_MOVE_SCALE : 1.0f;
}

ARM_BODY_CLIP MissileArm::GetBodyClip() const
{
	ARM_BODY_CLIP clip;
	if (m_Phase.IsIdle()) return clip;
	clip.Active = true;
	clip.Kind = ATTACK_CLIP::GunlanceShot;
	if (m_Phase.GetPhase() == MISSILE_AIM) {
		clip.Time = SHOT_AIM_CLIP_SECONDS;
		return clip;
	}
	// 撃ってから次に撃てるまでに、反動を1回見せる。
	const float total = PHASE_SECONDS[MISSILE_FIRE] + PHASE_SECONDS[MISSILE_COOL];
	const float elapsed = m_Phase.GetTime() + (m_Phase.GetPhase() == MISSILE_COOL ? PHASE_SECONDS[MISSILE_FIRE] : 0.0f);
	clip.Time = SHOT_AIM_CLIP_SECONDS + SHOT_RECOIL_CLIP_SECONDS * fminf(1.0f, elapsed / total);
	return clip;
}

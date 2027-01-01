#include "game/arm_strongest.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "game/camera.h"
#include "game/fighter.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "physics/areacalc.h"
#include "physics/armcalc.h"
#include "physics/playercalc.h"
#include "physics/strongestlookcalc.h"
#include "physics/toycalc.h"
#include "render/shape.h"
#include <math.h>

// 調整用の値
// 耐久はない（ArmManager::IsUnbreakable）。何回使っても壊れない。
// 吹き飛ばしの強さは、ハンマーの長押し（衝撃の 2.8）を基準に、巨大拳は 2.5 倍・叩きつけは 3.75 倍（最初の 10 倍・15 倍から2回半分にした。管理者が決めた。2026-12-04・2026-12-07）。
// 持っている人は、受けるダメージと吹っ飛びが増える（fighter.cpp の STRONGEST_HELD_〇〇）。
static constexpr float BASE_POWER = 2.8f; // 吹き飛ばしの強さの基準（ハンマーの長押しの衝撃）
// ---- 単押し「異空間の巨大拳」 ----
static constexpr float WINDUP_SECONDS = 0.15f; // 押してから輪が開き、拳を撃つまでの秒
static constexpr float WINDUP_MOVE_SCALE = 0.3f; // 輪が開く間の歩く速さの倍率
static constexpr float RING_SIDE = 1.7f; // 輪の中心の、足元から押した手の側へのずれ
static constexpr float RING_BACK = 0.5f; // 輪の中心の、足元から後ろへのずれ
static constexpr float RING_UP = 2.9f; // 輪の中心の、足元からの高さ
static constexpr float RING_RADIUS = 1.3f; // 開き切った輪の半径（見た目だけ）
static constexpr float RING_OPEN_SECONDS = 0.09f; // 押してから輪が開き切るまでの秒（見た目だけ）
static constexpr float FIST_REACH = 4.0f; // 拳の終点の、足元からの水平の距離（ロックした相手との距離にかかわらず固定）
static constexpr float FIST_END_UP = 1.0f; // 拳の終点の、足元からの高さ
static constexpr float FIST_SECONDS = 0.15f; // 拳が輪を出てから終点に着くまでの秒
static constexpr float FIST_DAMAGE = 45.0f;
static constexpr float FIST_POWER = BASE_POWER * 2.5f; // 7
static constexpr float FIST_UP = 0.36397f; // 前斜め上 20°（tan 20°）
static constexpr float FIST_RECOVER_SECONDS = 0.6f; // 撃ったあと動けない秒
static constexpr float FIST_SHAKE = 1.0f; // 当てたときに足す重い画ぶれ（当てた人と当てられた人）
// ---- 長押し「飛び込み叩きつけ」（跳躍の軌道は physics/strongestcalc） ----
static constexpr float CHARGE_MOVE_SCALE = 0.3f; // 長押しの構えの間の歩く速さの倍率
static constexpr float SLAM_RADIUS = 3.0f; // 叩きつけの直撃の範囲（叩いた巨大拳の所の、地面の上 1m を中心にした球）
static_assert(SLAM_RADIUS == TOY_DUST_RING_RADIUS, "散る○の円周は、直撃の範囲に合わせる");
static constexpr float SLAM_HEIGHT = 1.0f;
static constexpr float SLAM_DAMAGE = 30.0f;
static constexpr float SLAM_POWER = BASE_POWER * 3.75f; // 10.5
static constexpr float SLAM_UP = 0.6f; // 外向きに斜め上（約 31°）へ飛ばす
static constexpr float SLAM_RECOVER_SECONDS = 1.5f; // 叩きつけた直後から動けない秒（後隙。2026-12-07 に 0.7 → 1.2、2026-12-17 に 1.2 → 1.5）
static constexpr float SLAM_SHAKE = 1.0f; // 叩きつけた人の画ぶれ
static constexpr float WAVE_SPEED = 25.0f; // 衝撃波が地面に沿って広がる速さ（m/秒）
static constexpr float WAVE_STUN_SECONDS = 1.0f; // 衝撃波が当たった瞬間からのスタンの秒
// ---- 見た目 ----
static constexpr XMFLOAT4 GOLD = { 1.0f, 0.8f, 0.3f, 1.0f }; // 腕の金色
static constexpr XMFLOAT4 WAVE_COLOR = { 3.0f, 2.3f, 0.7f, 1.0f }; // 広がる衝撃波と着地点の輪（陰でも金色に見えるよう 1 より明るくする）
static constexpr PARTICLE_COLOR GOLD_TINT = { 1.0f, 0.85f, 0.4f, 1.0f }; // 粒の白金色
static constexpr PARTICLE_COLOR DARK_TINT = { 0.25f, 0.2f, 0.3f, 1.0f }; // 防がれたときの暗い火花
static constexpr float BIG_ARM_RADIUS = 0.45f; // 巨大な腕の太さ（半径。単押しの腕の当たりも同じ大きさ）
static constexpr float BIG_FIST_RADIUS = 0.9f; // 巨大な拳の大きさ（半径。単押しの拳の当たりも同じ大きさ）
static constexpr float RING_HITBOX_RADIUS = 0.08f; // F8 で輪の十字を描く太さ
static constexpr float SLAM_RING_SIDE = 1.7f; // 長押しの左右の輪の、足元から横へのずれ
static constexpr float SLAM_RING_FORWARD = 2.2f; // 長押しの輪の、足元から前への距離（視界をふさがないよう体の前に開く）
static constexpr float SLAM_RING_UP = 3.6f; // 長押しの輪の、足元からの高さ（下を向いて開く）
static constexpr float SLAM_FIST_PEEK = 0.9f; // 飛び込み中に輪から下へ出ている巨大拳の長さ
static constexpr float SLAM_FIST_SIDE = 0.85f; // 叩きつけた2つの巨大拳の、真ん中から左右へのずれ（拳どうしが合わさる）
static constexpr float SLAM_FIST_FORWARD = 1.7f; // 叩きつけた巨大拳の、足元から前への距離（直撃と衝撃波の中心。狙った相手の手前にこの分だけ空けて着地する）
static constexpr float SLAM_FIST_GROUND_UP = 0.7f; // 叩きつけた巨大拳の中心の、地面からの高さ（少しめり込む）
static constexpr int WAVE_SEGMENTS = 64; // 衝撃波の輪を描く円柱の数
static constexpr float WAVE_LINE_RADIUS = 0.12f;
static constexpr float WAVE_LIFT = 0.1f; // 衝撃波の輪の、地面からの高さ
static constexpr float WAVE_STEP_MAX = 0.5f; // 隣の点とこれより高さが違えば、輪をつながない（段差）
static constexpr float GUIDE_DOT_RADIUS = 0.1f; // 長押しの軌道に並べる球の半径
static constexpr float GUIDE_DOT_ALPHA = 0.5f; // 軌道の球の濃さ
static constexpr float GUIDE_GHOST_ALPHA = 0.4f; // 途中の自分の姿の濃さ
static constexpr float GUIDE_LINE_RADIUS = 0.05f;
static constexpr int GUIDE_RING_SEGMENTS = 24;
static constexpr XMFLOAT4 GUIDE_OUT_COLOR{ 3.0f, 1.1f, 0.2f, 1.0f }; // 場外へ出るときの予測の色（陰でも見えるよう 1 より明るくする）
static constexpr float GHOST_CLIP_TIME = 20.0f / 60.0f; // 軌道の途中の自分に見せる、長押しのクリップの位置（両腕を振り上げた所）
static constexpr float CAPSULE_LENGTH = 1.5f; // カプセルに飾る巨大拳の長さ（m。armcapsule.cpp の DISPLAY_LENGTH と同じ）
static constexpr float RECOIL_SECONDS = 0.13f; // 巨大拳を当てたとき、装甲が沈んで戻るまでの秒
static constexpr float SLAM_RECOIL_SECONDS = 0.22f; // 着地で装甲が沈んで戻るまでの秒
static constexpr float SLAM_FIST_SECONDS = 0.15f; // 跳び始めに、輪が開いてから拳が出てくるまでの秒
static constexpr float SLAM_HIDDEN = 1.33f; // 跳び始めに、拳の中心を輪の奥へ隠しておく長さ（m）
static constexpr float EQUIP_SECONDS = 0.4f; // 装着の動きの長さ
static constexpr float IDLE_SECONDS = 2.0f; // 待機の動きの長さ
static constexpr float STAND_SPEED = 0.6f; // これより遅ければ立ち止まっているとみなし、足も攻撃の動きにする（m/秒）
static constexpr float LEGS_SECONDS = 0.12f; // 足の動きを切り替える秒
static constexpr float AIR_BLEND_SECONDS = 5.5f / 60.0f; // 地上と空中の体の動きを切り替える秒（着地の前から戻し始める）
static constexpr float CLOSING_SPEED = 1.6f; // 中断したときに輪を閉じる速さの倍率
static constexpr float CALM_GLOW = 0.4f; // 「光と揺れをおさえる」のときの、光の上乗せの倍率
static constexpr float CALM_SPIN = 0.5f; // そのときの、輪の内側の回る速さの倍率
static constexpr float REST_GLOW = 0.45f; // ふだんの光の明るさ
static constexpr PARTICLE_COLOR DISSOLVE_TINT = { 0.72f, 0.48f, 1.0f, 1.0f }; // ほどける拳から出る紫の粒
static constexpr float HIT_RUMBLE = 1.0f;
static constexpr float HIT_RUMBLE_SECONDS = 0.35f;

static constexpr VEC3 UPWARD{ 0.0f, 1.0f, 0.0f };

static XMFLOAT3 ToFloat3(const VEC3& v) { return { v.X, v.Y, v.Z }; }

StrongestArm::StrongestArm(int hand, const ARM_LINKS& links) : Arm(hand, links), m_Look(hand)
{
	Reset();
}

void StrongestArm::DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3&, float) const
{
	m_Look.DrawResting(GetPlayer().GetCharacter(), shoulder, dir, 1.0f);
}

void StrongestArm::DrawDisplay(const VEC3& root, const VEC3& dir, float size) const
{
	m_Look.DrawTrophy(root, dir, CAPSULE_LENGTH * size);
}

void StrongestArm::StopMotion()
{
	m_State = State::Idle;
	m_Time = 0.0f;
	m_Hits.Clear();
	m_Leap = {};
	m_FlightStep = {};
	m_HitTime = -1.0f;
}

void StrongestArm::Reset()
{
	StopMotion();
	m_WaveActive = false;
	m_WaveHits.Clear();
	m_ClosingCount = 0;
}

void StrongestArm::Unequip()
{
	Reset();
	m_EquipTime = 0.0f;
}

void StrongestArm::Interrupt()
{
	if (GetPlayer().DidRespawn()) {
		Reset();
		return;
	}
	STRONGEST_PORTAL portals[2];
	STRONGEST_FIST fists[2];
	const int count = GetScene(portals, fists);
	if (count > 0) {
		for (int i = 0; i < count; ++i) m_Closing[i] = portals[i];
		m_ClosingCount = count;
		m_ClosingTime = 0.0f;
	}
	StopMotion();
	UpdateWave(fmaxf(0.0f, GameTimeGetDeltaTime()));
}

VEC3 StrongestArm::GetFeet() const
{
	const XMFLOAT3 feet = GetPlayer().GetPosition();
	return { feet.x, feet.y, feet.z };
}

VEC3 StrongestArm::GetRingCenter() const
{
	return StrongestCalcRingCenter(GetFeet(), GetForward(), GetHand(), RING_SIDE, RING_BACK, RING_UP);
}

void StrongestArm::PlanLeap()
{
	// 場外からは、だれも狙わない（好きな相手へ向けて戻れないように）。カメラの向きへ決まった距離だけ跳ぶ。
	const VEC3 feet = GetFeet();
	const STAGE& stage = GetStage().GetStage();
	const int target = IsOffStage() ? -1 : GetAimTarget();
	VEC3 landing{}, aim{};
	if (target >= 0 && StrongestCalcLeapLanding(stage, feet, GetFighters().GetBodyPoint(target, 0.0f), SLAM_FIST_FORWARD, landing, aim)) {
		const VEC3 flat{ aim.X - feet.X, 0.0f, aim.Z - feet.Z };
		m_LeapDirection = StrongestCalcSteer(flat.X != 0.0f || flat.Z != 0.0f ? flat : GetAim(false), {}, 0.0f);
		m_Leap = StrongestCalcPlanLeap(feet, landing);
	}
	else {
		const float yaw = GetCamera().GetYaw();
		m_LeapDirection = { sinf(yaw), 0.0f, cosf(yaw) };
		m_Leap = StrongestCalcFixedLeap(feet, m_LeapDirection);
	}
	m_Guide = StrongestCalcPredictLeap(m_Leap, stage, GameTimeGetDeltaTime());
}

void StrongestArm::HitTarget(int target, const VEC3& launch, float damage, float power)
{
	const bool guarded = GetFighters().IsGuarded(target, GetSlot());
	const VEC3 chest = GetFighters().GetBodyPoint(target, 0.55f);
	const VEC3 flat = StrongestCalcSteer({ launch.X, 0.0f, launch.Z }, {}, 0.0f);
	if (GetFighters().Launch(target, GetSlot(), launch, damage, power)) {
		// 白金色の閃光・重い画ぶれ（ヒットストップは Launch が強さから決める）。
		GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, chest, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
		GetFighters().SpawnEffect(EFFECT_HIT_RING_LARGE, chest, flat, &GOLD_TINT);
		GetFighters().AddShake(target, FIST_SHAKE);
		GetFighters().AddShake(GetSlot(), FIST_SHAKE);
		PlayHitSe(SE_STRONG_HIT, target);
		Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
	}
	else if (guarded) {
		// 防がれたら暗い火花と音。
		GetFighters().SpawnEffect(EFFECT_HIT_SPARK_MEDIUM, chest, Vec3Scale(flat, -1.0f), &DARK_TINT);
		PlayHitSe(SE_ARM_GUARD, target);
	}
}

// 当たり判定の表示に、輪の縦と横の直径を細い十字で出す（輪は当たりを持たない。見た目だけ）。
void StrongestArm::ShowRing(const VEC3& center, const VEC3& facing, const VEC3& up, float radius) const
{
	if (radius <= 0.0f) return;
	const VEC3 flat = StrongestCalcSteer({ facing.X, 0.0f, facing.Z }, {}, 0.0f);
	const VEC3 side{ flat.Z * radius, 0.0f, -flat.X * radius };
	const VEC3 rise = Vec3Scale(up, radius);
	GetFighters().ShowHitCapsule({ Vec3Sub(center, side), Vec3Add(center, side), RING_HITBOX_RADIUS }, HITBOX_COLOR_RING);
	GetFighters().ShowHitCapsule({ Vec3Sub(center, rise), Vec3Add(center, rise), RING_HITBOX_RADIUS }, HITBOX_COLOR_RING);
}

void StrongestArm::FireFist()
{
	const VEC3 start = GetRingCenter();
	const VEC3 feet = GetFeet();
	const int target = GetAimTarget();
	// ロックオン中は足元から見た相手の向き、していなければ正面。リーチはいつも同じ。
	const VEC3 aim = target >= 0 ? Vec3Sub(GetFighters().GetBodyPoint(target, 0.0f), feet) : GetAim(false);
	const VEC3 end = StrongestCalcFistEnd(feet, aim, FIST_REACH, FIST_END_UP);
	m_FistPath = { start, end, BIG_FIST_RADIUS, BIG_ARM_RADIUS };
	m_Hits.Clear();
	m_HitTime = -1.0f;
	m_State = State::Fist;
	m_Time = 0.0f;
	PlaySe(SE_STRONG_FIST);
	GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, start, { 0.0f, 1.0f, 0.0f }, &DISSOLVE_TINT);
}

void StrongestArm::UpdateFist(float dt)
{
	const float before = fminf(1.0f, m_Time / FIST_SECONDS);
	m_Time += dt;
	const float reach = fminf(1.0f, m_Time / FIST_SECONDS);
	const VEC3 line = Vec3Sub(m_FistPath.End, m_FistPath.Start);
	const VEC3 tip = StrongestCalcFistPoint(m_FistPath, reach);
	VEC3 flat = StrongestCalcSteer({ line.X, 0.0f, line.Z }, {}, 0.0f);
	if (line.X == 0.0f && line.Z == 0.0f) flat = GetForward();
	// 当たり判定の表示（見た目だけ）。拳と腕を分けて出す。
	GetFighters().ShowHitCapsule(StrongestCalcFistCapsule(m_FistPath, before, reach), HITBOX_COLOR_FIST);
	GetFighters().ShowHitCapsule(StrongestCalcArmCapsule(m_FistPath, reach), HITBOX_COLOR_FIST);
	ShowRing(m_FistPath.Start, flat, UPWARD, RING_RADIUS);
	StrikePillars([&](const CAPSULE& body) { return StrongestCalcHitsFist(m_FistPath, before, reach, body); }, FIST_DAMAGE, flat);
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		// 拳と腕は同じ1つの攻撃：記録（m_Hits）を分けないので、両方に触れても当たるのは1回だけ。
		if (!target.Available || !StrongestCalcHitsFist(m_FistPath, before, reach, target.Body) || !m_Hits.TryAdd(i)) continue;
		HitTarget(i, AreaCalcLaunchDirection(flat, FIST_UP), FIST_DAMAGE, FIST_POWER);
		m_HitTime = 0.0f;
	}
	GetFighters().SpawnEffect(EFFECT_TRAIL, tip, flat, &GOLD_TINT);
	if (reach >= 1.0f) {
		// 終点の、自分の足元の高さから、腕と同じ色の○を上へ散らす（空振りでも出す。見た目だけ。地面に広がる輪は、当たりがあるように見えるので使わない）。
		GetFighters().SpawnToyDust({ m_FistPath.End.X, GetPlayer().GetPosition().y, m_FistPath.End.Z }, { GOLD.x, GOLD.y, GOLD.z, GOLD.w });
		m_State = State::FistRecover;
		m_Time = 0.0f;
	}
}

void StrongestArm::StartLeap()
{
	PlanLeap(); // 狙う足元は、この瞬間の相手の位置で決める（跳んだあとは変えない）
	m_FlightStep = {};
	m_State = State::Leap;
	m_Time = 0.0f;
	PlaySe(SE_STRONG_LEAP);
	GetFighters().SpawnEffect(EFFECT_AIR_RING, GetFeet(), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
}

void StrongestArm::Slam(const VEC3& feet)
{
	// 当たりの中心は、2つの巨大拳が叩いた所（見た目と同じ、足元の前）。
	const VEC3 point = Vec3Add(feet, Vec3Scale(m_LeapDirection, SLAM_FIST_FORWARD));
	// 直撃：叩いた所のまわりの相手を、外向きの斜め上へほぼ確実に場外まで飛ばす。
	const SPHERE impact{ { point.X, point.Y + SLAM_HEIGHT, point.Z }, SLAM_RADIUS };
	GetFighters().ShowHitSphere(impact, HITBOX_COLOR_FIST); // 当たり判定の表示（見た目だけ）
	StrikePillars([&](const CAPSULE& body) { return CollisionSphereCapsule(impact, body).Hit; }, SLAM_DAMAGE, m_LeapDirection);
	m_Hits.Clear();
	m_WaveHits.Clear();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const TENTACLE_TARGET target = GetFighters().GetMeleeTarget(i, GetSlot());
		if (!target.Available || !CollisionSphereCapsule(impact, target.Body).Hit || !m_Hits.TryAdd(i)) continue;
		m_WaveHits.TryAdd(i); // 直撃した相手には、衝撃波のスタンを重ねない
		HitTarget(i, AreaCalcRadialDirection(impact.Center, target.Body, SLAM_UP, m_LeapDirection), SLAM_DAMAGE, SLAM_POWER);
	}
	// 衝撃波：叩きつけた地点から地面に沿ってフィールド全体へ1回広がる。
	// 移動させる床（ダッシュ板・ジャンプ台）に着地したときは、後隙の間に運ばれてしまうので出さない（直撃と硬直はそのまま）。
	m_WaveActive = CanEmitLandingWave(feet);
	m_WaveDust = m_WaveActive;
	m_WaveCenter = point;
	m_WaveRadius = 0.0f;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const XMFLOAT3 other = GetFighters().GetFighter(i).GetPosition();
		m_WaveFeet[i] = { other.x, other.y, other.z };
	}
	m_WaveMaxRadius = StrongestCalcWaveMaxRadius(GetStage().GetStage(), point);
	GetFighters().SpawnEffect(EFFECT_FLASH_WHITE, point, { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
	GetFighters().AddShake(GetSlot(), SLAM_SHAKE);
	PlaySe(SE_STRONG_SLAM);
	if (m_WaveActive) PlaySe(SE_STRONG_QUAKE, 0.68f);
	Rumble(HIT_RUMBLE, HIT_RUMBLE, HIT_RUMBLE_SECONDS);
	m_State = State::SlamRecover;
	m_Time = 0.0f;
}

void StrongestArm::UpdateWave(float dt)
{
	if (!m_WaveActive) return;
	const float before = m_WaveRadius;
	if (m_WaveDust && before > 0.0f) {
		// 直撃の止め（ヒットストップ）が明けて輪が広がり始めるのと同時に、直撃の範囲の円周から○を散らす。
		m_WaveDust = false;
		GetFighters().SpawnToyDustRing(m_WaveCenter, { GOLD.x, GOLD.y, GOLD.z, GOLD.w });
	}
	m_WaveRadius += WAVE_SPEED * dt;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const Fighter& fighter = GetFighters().GetFighter(i);
		const XMFLOAT3 position = fighter.GetPosition();
		const VEC3 feet{ position.x, position.y, position.z };
		const VEC3 previous = m_WaveFeet[i];
		m_WaveFeet[i] = feet;
		if (!GetFighters().GetMeleeTarget(i, GetSlot()).Available) continue;
		if (!StrongestCalcWaveReaches(m_WaveCenter, before, m_WaveRadius, previous, feet, fighter.IsOnGround())) continue;
		if (!m_WaveHits.TryAdd(i)) continue;
		if (GetFighters().ApplyStatus(i, GetSlot(), STATUS_STUN, WAVE_STUN_SECONDS, 0.0f)) {
			GetFighters().SpawnEffect(EFFECT_DUST_RING, GetFighters().GetBodyPoint(i, 0.0f), { 0.0f, 1.0f, 0.0f }, &GOLD_TINT);
			PlayHitSe(SE_STRONG_WAVE, i);
		}
	}
	if (m_WaveRadius >= m_WaveMaxRadius) m_WaveActive = false;
}

void StrongestArm::Update(const ARM_INPUT& input)
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	if (GetPlayer().DidRespawn()) Reset();
	switch (m_State) {
	case State::Idle:
		if (input.Tap) {
			m_State = State::Windup;
			m_Time = 0.0f;
			PlaySe(SE_STRONG_GATE);
		}
		else if (input.HoldStarted) {
			m_State = State::Charge;
			m_Time = 0.0f;
			m_ChargeTime = 0.0f;
			PlanLeap();
			PlaySe(SE_STRONG_MARK);
		}
		break;
	case State::Windup:
		m_Time += dt;
		ShowRing(GetRingCenter(), GetAim(false), UPWARD, RING_RADIUS * fminf(1.0f, m_Time / RING_OPEN_SECONDS));
		if (m_Time >= WINDUP_SECONDS) FireFist();
		break;
	case State::Fist:
		UpdateFist(dt);
		break;
	case State::FistRecover:
		m_Time += dt;
		if (m_Time >= FIST_RECOVER_SECONDS) {
			PlaySe(SE_STRONG_SEAL, 0.67f);
			m_State = State::Idle;
		}
		break;
	case State::Charge:
		// 離すか、構え始めから2秒（長押しの共通の上限）で跳ぶ。押していないのに跳ばないまま終わったら、出さずにやめる。
		if (input.HoldTriggered && WillLockOtherHandOnHoldTrigger()) StartLeap();
		else if (input.HoldTriggered || !input.Pressed) m_State = State::Idle;
		else {
			PlanLeap();
			m_ChargeTime += dt;
		}
		break;
	case State::Leap:
		m_Time += dt;
		for (int i = 0; i < 2; ++i) ShowRing(GetSlamRing(i), m_LeapDirection, m_LeapDirection, RING_RADIUS * fminf(1.0f, m_Time / RING_OPEN_SECONDS));
		// 着地したら叩きつける。場外へ出たり引っぱられたりしたら、叩きつけずにやめる。
		if (m_FlightStep.Event == SPEAR_FLIGHT_EVENT::Landed) Slam(m_FlightStep.Impact);
		else if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || GetPlayer().IsPulled()) {
			m_State = State::Idle;
			m_FlightStep = {};
		}
		break;
	case State::SlamRecover:
		m_Time += dt;
		if (m_Time >= SLAM_RECOVER_SECONDS) m_State = State::Idle;
		else SpawnDissolve();
		break;
	}
	UpdateWave(dt);
	if (m_HitTime >= 0.0f) m_HitTime += dt;
	StepBody(dt);
}

ARM_RECOVERY StrongestArm::GetRecovery() const
{
	if (m_State != State::SlamRecover) return {};
	return { fmaxf(0.0f, SLAM_RECOVER_SECONDS - m_Time), SLAM_RECOVER_SECONDS };
}

bool StrongestArm::StepBodyMotion(PlayerBodyCalc& body, bool, float dt)
{
	if (m_State != State::Leap) return false;
	if (m_FlightStep.Event != SPEAR_FLIGHT_EVENT::Moving || dt <= 0.0f) return true;
	m_Leap.Feet = { body.GetX(), body.GetY(), body.GetZ() };
	m_FlightStep = StrongestCalcStepLeap(m_Leap, GetStage().GetStage(), dt);
	body.SetPosition(m_Leap.Feet);
	body.SetVelocity(m_FlightStep.Event == SPEAR_FLIGHT_EVENT::Landed ? VEC3{} : StrongestCalcLeapVelocity(m_Leap));
	body.SetOnGround(m_FlightStep.OnGround);
	return true;
}

void StrongestArm::DrawGuide() const
{
	if (m_State != State::Charge && m_State != State::Leap) return;
	XMFLOAT4 color = m_Guide.Landed ? WAVE_COLOR : GUIDE_OUT_COLOR;
	if (m_Guide.Landed) {
		// 叩く所に、直撃の範囲の輪を出す。
		const VEC3 p = Vec3Add(m_Guide.Landing, Vec3Scale(m_LeapDirection, SLAM_FIST_FORWARD));
		const float y = p.Y + WAVE_LIFT;
		XMFLOAT3 previous{ p.X + SLAM_RADIUS, y, p.Z };
		for (int i = 1; i <= GUIDE_RING_SEGMENTS; ++i) {
			const float angle = XM_2PI * i / GUIDE_RING_SEGMENTS;
			const XMFLOAT3 next{ p.X + cosf(angle) * SLAM_RADIUS, y, p.Z + sinf(angle) * SLAM_RADIUS };
			ShapeDrawCylinder(previous, next, GUIDE_LINE_RADIUS, color);
			previous = next;
		}
	}
	if (m_State != State::Charge) return;
	// 跳んでいる途中の自分を、軌道の 2/5・3/5・4/5 に薄く見せる（半透明なので、姿も球も遠い方から描く）。
	GetPlayer().DrawGhosts(m_Guide.Ghosts, STRONGEST_LEAP_GUIDE::GHOST_COUNT, atan2f(m_LeapDirection.X, m_LeapDirection.Z),
		{ true, ATTACK_CLIP::StrongSlam, GHOST_CLIP_TIME, true }, GetHand(), GUIDE_GHOST_ALPHA);
	color.w = GUIDE_DOT_ALPHA;
	for (int i = STRONGEST_LEAP_GUIDE::DOT_COUNT - 1; i >= 0; --i) ShapeDrawSphere(ToFloat3(m_Guide.Dots[i]), GUIDE_DOT_RADIUS, color);
}

void StrongestArm::DrawLeftover()
{
	// 広がる衝撃波：その場所の地面の高さに金色の輪（高台の上でも見え、ジャンプでよけられるように）。
	if (!m_WaveActive || m_WaveRadius <= 0.0f) return;
	const STAGE& stage = GetStage().GetStage();
	XMFLOAT3 previous{};
	bool connected = false;
	for (int i = 0; i <= WAVE_SEGMENTS; ++i) {
		const float angle = XM_2PI * i / WAVE_SEGMENTS;
		XMFLOAT3 next{ m_WaveCenter.X + cosf(angle) * m_WaveRadius, 0.0f, m_WaveCenter.Z + sinf(angle) * m_WaveRadius };
		const bool ground = StageCalcGroundHeight(stage, next.x, next.z, next.y);
		next.y += WAVE_LIFT;
		if (ground && connected && fabsf(next.y - previous.y) <= WAVE_STEP_MAX) ShapeDrawCylinder(previous, next, WAVE_LINE_RADIUS, WAVE_COLOR);
		previous = next;
		connected = ground;
	}
}

VEC3 StrongestArm::GetSlamRing(int side) const
{
	return StrongestCalcRingCenter(GetFeet(), m_LeapDirection, side, SLAM_RING_SIDE, -SLAM_RING_FORWARD, SLAM_RING_UP);
}

float StrongestArm::Calm(float glow) const
{
	return GetCamera().IsCalm() ? fminf(glow, REST_GLOW + (glow - REST_GLOW) * CALM_GLOW) : glow;
}

float StrongestArm::GetTapFrame() const
{
	if (m_State == State::Windup) return fminf(STRONGEST_TAP_FIRE_FRAME, m_Time * 60.0f);
	if (m_State == State::Fist) return fminf(STRONGEST_TAP_END_FRAME, STRONGEST_TAP_FIRE_FRAME + m_Time * 60.0f);
	return fminf(STRONGEST_TAP_LAST_FRAME, STRONGEST_TAP_END_FRAME + m_Time * 60.0f);
}

float StrongestArm::GetLandingTime() const
{
	return m_Guide.Landed ? m_Guide.Seconds : -1.0f;
}

float StrongestArm::GetSlamFrame() const
{
	if (m_State == State::SlamRecover) return STRONGEST_SLAM_HIT_FRAME + m_Time * 60.0f;
	return StrongestLookLeapFrame(m_Leap.Time, GetLandingTime());
}

// 立ち止まっていれば足も攻撃の動きにし、歩いていれば上半身だけにする。空中の動きは、着地の少し前から地上の動きへ戻す。
void StrongestArm::StepBody(float dt)
{
	const VEC3 feet = GetFeet();
	const float rise = dt > 0.0f ? (feet.Y - m_LastY) / dt : 0.0f;
	m_LastY = feet.Y;
	const bool ground = GetPlayer().IsOnGround();
	bool air = !ground;
	float floor = 0.0f;
	if (air && rise < 0.0f && StageCalcGroundHeight(GetStage().GetStage(), feet.X, feet.Z, floor)
		&& feet.Y >= floor && (feet.Y - floor) <= -rise * AIR_BLEND_SECONDS) air = false;
	const bool legs = ground ? GetPlayer().GetSpeed() < STAND_SPEED : m_State != State::Charge;
	if (m_State == State::Idle) {
		m_Legs = legs ? 1.0f : 0.0f;
		m_Air = air ? 1.0f : 0.0f;
		return;
	}
	const float legStep = dt / LEGS_SECONDS, airStep = dt / AIR_BLEND_SECONDS;
	m_Legs = legs ? fminf(1.0f, m_Legs + legStep) : fmaxf(0.0f, m_Legs - legStep);
	m_Air = air ? fminf(1.0f, m_Air + airStep) : fmaxf(0.0f, m_Air - airStep);
}

int StrongestArm::GetScene(STRONGEST_PORTAL (&portals)[2], STRONGEST_FIST (&fists)[2]) const
{
	const float spinRate = GetCamera().IsCalm() ? CALM_SPIN : 1.0f;
	for (STRONGEST_PORTAL& portal : portals) {
		portal.Seconds = m_Spin;
		portal.SpinRate = spinRate;
	}
	if (m_State == State::Windup || m_State == State::Fist || m_State == State::FistRecover) {
		// 輪は押した手の側の後ろに開き、撃ったあとはその場に残る。
		const float frame = GetTapFrame();
		STRONGEST_PORTAL& portal = portals[0];
		STRONGEST_FIST& fist = fists[0];
		const bool windup = m_State == State::Windup;
		portal.Center = windup ? GetRingCenter() : m_FistPath.Start;
		const VEC3 aim = windup ? GetAim(false) : Vec3Sub(m_FistPath.End, m_FistPath.Start);
		portal.Facing = StrongestCalcSteer({ aim.X, 0.0f, aim.Z }, {}, 0.0f);
		portal.Frame = frame;
		portal.Glow = Calm(StrongestLookPortalGlow(frame));
		portal.Omen = StrongestLookOmen(frame);
		const float length = windup ? 0.0f : Vec3Length(aim);
		fist.Direction = length > 0.0f ? Vec3Scale(aim, 1.0f / length) : portal.Facing;
		fist.Extend = StrongestLookTapExtend(frame, length);
		fist.Frame = frame;
		fist.Recoil = StrongestLookRecoil(m_HitTime, RECOIL_SECONDS);
		fist.Glow = portal.Glow;
		portal.Extend = fist.Extend;
		if (frame >= STRONGEST_TAP_CLOSE_FRAME) fist.Dissolve = 1.0f; // もう輪の奥にいる
		return 1;
	}
	if (m_State != State::Leap && m_State != State::SlamRecover) return 0;
	// 体の前の上空に下向きに開いた2つの輪から、足元の前の地面へ振り下ろす。
	const bool landed = m_State == State::SlamRecover;
	const float swing = landed ? 1.0f : StrongestLookSwing(m_Leap.Time, GetLandingTime());
	const VEC3 right{ m_LeapDirection.Z, 0.0f, -m_LeapDirection.X };
	for (int i = 0; i < 2; ++i) {
		STRONGEST_PORTAL& portal = portals[i];
		STRONGEST_FIST& fist = fists[i];
		portal.Center = GetSlamRing(i);
		portal.Facing = { 0.0f, -1.0f, 0.0f };
		portal.Up = m_LeapDirection;
		portal.Frame = StrongestLookSlamPortalFrame(landed, m_Time);
		portal.Glow = Calm(landed ? StrongestLookPortalGlow(STRONGEST_TAP_FIRE_FRAME + m_Time * 60.0f) : StrongestLookPortalGlow(fminf(STRONGEST_TAP_FIRE_FRAME, m_Time * 60.0f)));
		const VEC3 raised = Vec3Add(portal.Center, { 0.0f, -SLAM_FIST_PEEK, 0.0f });
		const VEC3 ground = StrongestCalcRingCenter(GetFeet(), m_LeapDirection, i, SLAM_FIST_SIDE, -SLAM_FIST_FORWARD, SLAM_FIST_GROUND_UP);
		const VEC3 line = Vec3Sub(Vec3Add(raised, Vec3Scale(Vec3Sub(ground, raised), swing)), portal.Center);
		const float length = Vec3Length(line);
		const float out = landed ? 1.0f : fminf(1.0f, m_Time / SLAM_FIST_SECONDS);
		fist.Direction = Vec3Scale(line, 1.0f / length);
		fist.Back = Vec3Scale(right, i == 0 ? -1.0f : 1.0f);
		fist.Extend = -SLAM_HIDDEN + (length + SLAM_HIDDEN) * out;
		fist.Frame = StrongestLookArmourFrame(fist.Extend);
		fist.Recoil = landed ? StrongestLookRecoil(m_Time, SLAM_RECOIL_SECONDS) : 0.0f;
		fist.Dissolve = landed ? StrongestLookDissolve(m_Time) : 0.0f;
		fist.Glow = portal.Glow;
		portal.Extend = fist.Dissolve >= 1.0f ? -SLAM_HIDDEN : fist.Extend;
	}
	return 2;
}

void StrongestArm::SpawnDissolve() const
{
	STRONGEST_PORTAL portals[2];
	STRONGEST_FIST fists[2];
	const int count = GetScene(portals, fists);
	for (int i = 0; i < count; ++i) {
		if (fists[i].Dissolve <= 0.0f || fists[i].Dissolve >= 1.0f) continue;
		// 消えていくきわを、らせんになぞりながら1粒ずつ出す。
		const float angle = m_Time * 37.0f + i * XM_PI;
		const VEC3 point = Vec3Add(portals[i].Center, Vec3Scale(fists[i].Direction, (fists[i].Extend + BIG_FIST_RADIUS * 0.5f) * (1.0f - fists[i].Dissolve)));
		const VEC3 around{ cosf(angle) * BIG_ARM_RADIUS, 0.0f, sinf(angle) * BIG_ARM_RADIUS };
		GetFighters().SpawnEffect(EFFECT_TRAIL, Vec3Add(point, around), UPWARD, &DISSOLVE_TINT);
	}
}

void StrongestArm::DrawFading() const
{
	STRONGEST_PORTAL portals[2];
	STRONGEST_FIST fists[2];
	const int count = GetScene(portals, fists);
	for (int i = 0; i < count; ++i) m_Look.DrawFilm(portals[i]);
	for (int i = 0; i < m_ClosingCount; ++i) m_Look.DrawFilm(m_Closing[i]);
}

void StrongestArm::Draw()
{
	const float dt = fmaxf(0.0f, GameTimeGetDeltaTime());
	m_Spin = fmodf(m_Spin + dt, 72.0f); // 渦の速さ（-55・-160・80 度/秒）がすべて1周にそろう秒で戻す
	m_EquipTime += dt;
	// 手元の腕：もう片方の手の飛び込みでも、両手で同じ動きをする。
	const ARM_BODY_CLIP body = GetArms().GetBodyClip(GetHand());
	STRONGEST_ARM_CLIP clip = m_EquipTime < EQUIP_SECONDS ? STRONGEST_ARM_CLIP::Equip : STRONGEST_ARM_CLIP::Idle;
	float seconds = clip == STRONGEST_ARM_CLIP::Equip ? m_EquipTime : fmodf(m_EquipTime - EQUIP_SECONDS, IDLE_SECONDS);
	float glow = StrongestLookHandGlow(STRONGEST_TAP_LAST_FRAME);
	const bool acting = body.Active;
	if (acting) {
		seconds = body.Time;
		if (body.Kind == ATTACK_CLIP::StrongCharge) {
			clip = STRONGEST_ARM_CLIP::Charge;
			glow = 1.2f + 0.6f * sinf(m_ChargeTime * XM_2PI / 0.6f);
		}
		else if (body.Kind == ATTACK_CLIP::StrongSlam) {
			clip = STRONGEST_ARM_CLIP::Slam;
			glow = body.Time * 60.0f < STRONGEST_SLAM_HIT_FRAME ? 1.8f : StrongestLookHandGlow(8.6f + (body.Time * 60.0f - STRONGEST_SLAM_HIT_FRAME) * 0.3f);
		}
		else {
			clip = STRONGEST_ARM_CLIP::Tap;
			glow = StrongestLookHandGlow(body.Time * 60.0f);
		}
	}
	m_Look.StepArm(GetPlayer().GetCharacter(), clip, seconds, dt);
	const float yaw = GetPlayer().GetYaw();
	VEC3 direction = m_Look.GetArmDirection(yaw);
	if (!acting) {
		// もう片方の手の攻撃につられて、腕ごと向きを変える。
		VEC3 weapon = direction;
		BlendClipPose(direction, weapon);
	}
	m_Look.DrawArm(GetDrawShoulder(), yaw, direction, 1.0f, Calm(glow));

	STRONGEST_PORTAL portals[2];
	STRONGEST_FIST fists[2];
	const int count = GetScene(portals, fists);
	for (int i = 0; i < count; ++i) {
		m_Look.DrawFist(portals[i], fists[i]);
		m_Look.DrawPortal(portals[i]);
	}
	// 中断したら、開いていた輪だけをすぐに閉じる。
	m_ClosingTime += dt;
	for (int i = 0; i < m_ClosingCount; ++i) {
		m_Closing[i].Frame = STRONGEST_TAP_CLOSE_FRAME + m_ClosingTime * 60.0f * CLOSING_SPEED;
		m_Closing[i].Extend = -SLAM_HIDDEN;
		m_Closing[i].Omen = 0.0f;
		m_Look.DrawPortal(m_Closing[i]);
	}
	if (m_ClosingCount > 0 && m_Closing[0].Frame >= STRONGEST_TAP_LAST_FRAME) m_ClosingCount = 0;
}

ARM_BODY_CLIP StrongestArm::GetBodyClip() const
{
	switch (m_State) {
	case State::Windup:
	case State::Fist:
	case State::FistRecover:
		return { true, ATTACK_CLIP::StrongTap, GetTapFrame() / 60.0f, true, m_Legs, ATTACK_CLIP::StrongTapAir, m_Air };
	case State::Charge:
		return { true, ATTACK_CLIP::StrongCharge, StrongestLookChargeTime(m_ChargeTime), true, m_Legs };
	case State::Leap:
	case State::SlamRecover:
		return { true, ATTACK_CLIP::StrongSlam, GetSlamFrame() / 60.0f, true };
	default:
		return {};
	}
}

bool StrongestArm::PosesBothHands() const
{
	return m_State == State::Leap || m_State == State::SlamRecover;
}

bool StrongestArm::IsActive() const
{
	return m_State != State::Idle;
}

bool StrongestArm::IsHolding() const
{
	return false;
}

bool StrongestArm::LocksOtherHand() const
{
	return m_State == State::Leap || m_State == State::SlamRecover;
}

bool StrongestArm::WillLockOtherHandOnHoldTrigger() const
{
	return m_State == State::Charge && !GetPlayer().IsPulled();
}

float StrongestArm::GetMoveScale() const
{
	if (m_State == State::Windup || m_State == State::Charge) return m_State == State::Windup ? WINDUP_MOVE_SCALE : CHARGE_MOVE_SCALE;
	if (m_State == State::Idle) return 1.0f;
	return 0.0f;
}

bool StrongestArm::BlocksJump() const
{
	return m_State == State::Fist || m_State == State::FistRecover || m_State == State::Leap || m_State == State::SlamRecover;
}

bool StrongestArm::BlocksDash() const
{
	return BlocksJump();
}

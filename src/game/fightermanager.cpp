#include "game/fightermanager.h"
#include "core/gametime.h"
#include "game/stage.h"
#include "audio/se.h"
#include "game/camera.h"
#include "game/arm.h"
#include "render/damagecolorcalc.h"
#include <math.h>

#ifdef _DEBUG
#include "core/debug_ostream.h"
#include <iostream>
#endif

// 調整用の値（1Pとダミー3体の配置は従来どおり）
static constexpr float SPAWN_X[FIGHTER_COUNT] = { 0.0f, 0.0f, -7.0f, 7.0f };
static constexpr float SPAWN_Z[FIGHTER_COUNT] = { 0.0f, 8.0f, 5.0f, 5.0f };
// GAME の復活先（浮島の中心と上面からの相対位置）
static constexpr VEC3 ISLAND_RESPAWN_OFFSETS[] = {
	{ 0.0f, 0.0f, -11.0f }, { 0.0f, 0.0f, 11.0f },
	{ -11.0f, 0.0f, 0.0f }, { 11.0f, 0.0f, 0.0f },
	{ -11.0f, 0.0f, -11.0f }, { -11.0f, 0.0f, 11.0f },
	{ 11.0f, 0.0f, -11.0f }, { 11.0f, 0.0f, 11.0f },
};
static constexpr int ISLAND_RESPAWN_COUNT = sizeof(ISLAND_RESPAWN_OFFSETS) / sizeof(ISLAND_RESPAWN_OFFSETS[0]);
static constexpr float HELD_WALL_CHECK_DISTANCE = 3.0f; // つかんだ人からの横の距離がこれ以内なら、離すときに間の壁を調べる（持つ所は約1.5m先）
static constexpr float SPAWN_SAFE_DISTANCE = 10.0f;
// ヒットストップ（当てた人と当てられた人だけ止める。plan/11_エフェクトと手ごたえ の 1-2）
static constexpr HITSTOP_PARAMS HITSTOP = {
	3.0f,	// これより小さいダメージ%は止めない（モーニングスターの回転の連続ヒットなど）
	6.0f,	// 「中」になるダメージ%（刀・ハンマーの単押し・ナックルの3段目など）
	11.0f,	// 「強」になるダメージ%（刀の突き・居合、ハンマーの空中・衝撃波、レーザーの砲）
	24.0f,	// 吹っ飛ぶ速さがこれ以上なら「決め手」（100% でハンマー・砲を受けたくらい）
	3, 6, 10, 20,	// 弱・中・強・決め手で止めるフレーム数（決め手は No.272 で 14 → 20）
};
// 画面の揺れ（当てた人・当てられた人の画面だけ。強さ 0〜1）
static constexpr float SHAKE_MEDIUM = 0.3f;		// 「中」の当たり
static constexpr float SHAKE_HEAVY = 0.6f;		// 「強」の当たり
static constexpr float SHAKE_FINISH = 1.0f;		// 「決め手」の当たり
static constexpr float SHAKE_RING_OUT_WALL = 0.6f;	// 横の壁（DEAD LINE）を越えて場外になった（場外にした人・された人）
static constexpr float SHAKE_RING_OUT_FALL = 0.4f;	// 下へ落ちて場外になった
// 強い当たりで、当てた人・当てられた人の画面のふちを一瞬白く光らせる強さ（0〜1）
static constexpr float EDGE_FLASH_HEAVY = 0.6f;	// 「強」の当たり
static constexpr float EDGE_FLASH_FINISH = 1.0f;	// 「決め手」の当たり
// 当たりの火花を出す場所
static constexpr float HIT_EFFECT_HEIGHT = 0.55f;	// 当てられた人の背の高さに対する割合（胸のあたり）
static constexpr float HIT_EFFECT_FORWARD = 0.45f;	// 胸から当てた人の側へずらす距離（体の表面のあたり）
// % が高い人の煙（plan/11 の 2-1b）
static constexpr float SMOKE_GRAY_SECONDS = 0.3f;	// 100% 以上で灰色の煙を出す間隔
static constexpr float SMOKE_BLACK_SECONDS = 0.12f;	// 150% 以上で黒い煙を出す間隔
static constexpr int SMOKE_SPARK_EVERY = 4;		// 黒い煙の何回に1回、小さな火花も出すか
static constexpr float SMOKE_HEIGHT = 0.8f;		// 煙を出す高さ（背の高さに対する割合）
static constexpr float RESPAWN_PILLAR_HEIGHT = 4.0f;	// 復活の光の柱が降り始める高さ
static constexpr float SHAKE_HEAVY_LAND = 0.2f;	// 重い着地の画面の揺れ（その人だけ）
static constexpr float TRAIL_SPEED = 9.0f;		// 吹っ飛び中、これより速ければ体の後ろに煙の尾を出す
static constexpr float TRAIL_SECONDS = 0.05f;		// 煙の尾を出す間隔（% が 100 以上ならこの半分）
static constexpr int WALL_HIT_HITSTOP_FRAMES = 4;	// 吹っ飛び中に壁にぶつかったとき止めるフレーム数
static constexpr float SHAKE_WALL_HIT = 0.3f;		// そのときの画面の揺れ（その人だけ）
static constexpr float DUST_HEIGHT = 0.05f;		// 足元の土ぼこりを出す高さ（背の高さに対する割合）
static constexpr float AIR_RING_HEIGHT = 0.1f;		// 空中ジャンプの輪を出す高さ
static constexpr float AIR_DASH_HEIGHT = 0.5f;		// 空中ダッシュの輪を出す高さ
// 撃破時のフィニッシュ演出（No.272。描画だけ）
static constexpr float KO_FULL_FLASH = 0.6f;		// 相手を場外にした・された瞬間の、画面全体の白い光
static constexpr float KO_FULL_FLASH_FINISH = 1.0f;	// 決め手で場外にしたときの、画面全体の白い光
static constexpr float KO_LINES = 1.0f;			// そのときの集中線の強さ
static constexpr float FINISH_TRAIL_RATE = 0.4f;	// 決め手で吹っ飛んでいる間、煙の尾を出す間隔にかける倍率（小さいほど濃い）

void FighterManager::LoadModels()
{
	for (int type = 0; type < CHARACTER_COUNT; ++type) {
		const CHARACTER_DATA& character = CHARACTER_DATA::Get(static_cast<CHARACTER_TYPE>(type));
		m_Models[type].Load(character.Paths, character.Bones);
	}
}

void FighterManager::Finalize()
{
	for (SkinnedModel& model : m_Models) model.Finalize();
}

void FighterManager::Initialize(const Stage& stage, const VersusCalc& participants, EffectManager& effects, ToyEffectManager& toys)
{
	m_Stage = &stage;
	m_Effects = &effects;
	m_Toys = &toys;
	m_Versus = participants;
	m_Versus.ResetMatch();
	const STAGE& platform = stage.GetStage();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Cameras[i] = nullptr;
		m_Arms[i] = nullptr;
		m_Escapes[i].Reset();
		m_Fighters[i].Initialize(stage, i, m_Versus.GetDevice(i),
			{ platform.CenterX + SPAWN_X[i] * m_MapScale, platform.TopY, platform.CenterZ + SPAWN_Z[i] * m_MapScale }, m_Models);
	}
}

void FighterManager::BindPlayer(int slot, const Camera& camera, const ArmManager& arms)
{
	if (!m_Versus.IsHuman(slot)) return;
	m_Cameras[slot] = &camera;
	m_Arms[slot] = &arms;
}

void FighterManager::SetMatchSettings(GAME_RULE rule, uint32_t seed, const MATCH_TUNING& tuning, bool tutorial)
{
	m_Rule = rule;
	m_Tutorial = tutorial;
	m_Spawn.SetSeed(seed);
	m_MapScale = TuningCalcValue(tuning, TUNING_MAP_SIZE);
	const STAGE& stage = m_Stage->GetStage();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Fighters[i].SetTuningScales(TuningCalcValue(tuning, TUNING_DAMAGE), TuningCalcValue(tuning, TUNING_KNOCKBACK));
		if (m_Tutorial) {
			// ダミーの復活の光や音も、マットの目印の上に出す。
			if (i == 0) m_Fighters[i].SetSpawn({ 0, stage.TopY, -6 }, 0);
			else m_Fighters[i].SetSpawn({ (i - 2) * 3.0f, stage.TopY, 7 }, XM_PI);
		}
		else if (i < stage.SpawnCount) {
			// 対戦マップは P1〜P4 の台帳の点から、体の正面を原点へ向けて始める。
			const VEC3& spawn = stage.Spawns[i];
			m_Fighters[i].SetSpawn(spawn, atan2f(-spawn.X, -spawn.Z));
		}
		else m_Fighters[i].SetSpawn({ stage.CenterX + SPAWN_X[i] * m_MapScale, stage.TopY, stage.CenterZ + SPAWN_Z[i] * m_MapScale });
	}
}

void FighterManager::Reset()
{
	// 得点だけでなく最後の攻撃者も消す。機器とスロットの対応は保つ。
	m_Versus.ResetMatch();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		m_Fighters[i].Reset();
		m_PendingShake[i] = 0.0f;
		m_PendingFlash[i] = {};
		m_FinishLaunched[i] = false;
		m_Escapes[i].Reset();
	}
	m_KoRecordCount = 0;
}

void FighterManager::Update()
{
	const float dt = GameTimeGetDeltaTime();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const bool wasInvincible = m_Fighters[i].IsInvincible();
		const bool flying = m_Fighters[i].IsKnockedBack();
		const DUMMY_EVENT event = m_Fighters[i].Update(m_Cameras[i], m_Arms[i]);
		if (flying) {
			const VEC3 feet = event == DUMMY_EVENT_OUT ? m_Fighters[i].GetOutPosition() : GetBodyPoint(i, 0);
			m_Versus.TrackFlight(i, feet, m_Fighters[i].IsKnockedBack());
		}
		if (event == DUMMY_EVENT_OUT) {
			// 得点を数えると最後の攻撃者が消えるので、その前に場外にした相手を覚える（復活待ちのカメラが映す）。
			m_Fighters[i].SetKoBy(m_Versus.GetLastAttacker(i));
			const float shake = StageCalcIsOut(m_Stage->GetStage(), m_Fighters[i].GetOutPosition().Y) ? SHAKE_RING_OUT_FALL : SHAKE_RING_OUT_WALL;
			AddShake(i, shake);
			AddShake(m_Versus.GetLastAttacker(i), shake);
			// 場外になった所に、その人の色の光の柱を立てる（下へ落ちたときは下から上へ）。
			const PARTICLE_COLOR color = GetEffectColor(i);
			SpawnEffect(shake == SHAKE_RING_OUT_FALL ? EFFECT_PILLAR_FALL : EFFECT_PILLAR_WALL, m_Fighters[i].GetOutPosition(), { 0.0f, 1.0f, 0.0f }, &color);
			const VEC3& exitPoint = m_Fighters[i].GetOutPosition();
			if (m_Toys) m_Toys->Spawn(TOY_OUT, exitPoint, GetToyColor(i));
			const SE_ID exitSound = StageCalcIsTopOut(m_Stage->GetStage(), exitPoint.Y) ? SE_OUT_TOP :
				(shake == SHAKE_RING_OUT_FALL ? SE_OUT_FALL : SE_OUT_WALL);
			const int last = m_Versus.GetLastAttacker(i);
			SePlayAt(exitSound, exitPoint, i, last);
			if (last < 0 && SeIsListener(i)) SePlay(SE_MATCH_SELF);
			else SePlayAt(exitSound == SE_OUT_TOP ? SE_OUT_STAR : SE_OUT_PIECES, exitPoint, i, last, 0.5f);
			// 決め手の当たりで飛んで場外になったら、太く高い光の柱と大きな衝撃の輪を重ねる（No.272）。
			const bool finish = m_FinishLaunched[i];
			m_FinishLaunched[i] = false;
			if (finish) {
				SpawnEffect(EFFECT_PILLAR_FINISH, exitPoint, { 0.0f, 1.0f, 0.0f }, &color);
				SpawnEffect(EFFECT_FINISH_RING, exitPoint, { 0.0f, 1.0f, 0.0f }, &color);
			}
			// 相手に場外にされたときは、場外にした人・された人の画面を白く光らせて集中線を出し、HUD の「KO!」へ記録を渡す。
			if (last >= 0) {
				const SCREEN_FLASH flash{ 0.0f, finish ? KO_FULL_FLASH_FINISH : KO_FULL_FLASH, KO_LINES };
				AddScreenFlash(i, flash);
				AddScreenFlash(last, flash);
				m_KoRecords[m_KoRecordCount % KO_RECORD_KEEP] = { last, i, finish };
				++m_KoRecordCount;
			}
			const int before = m_Versus.GetScore(last);
			m_Versus.RecordOut(i);
			if (m_Toys && IsActive(last) && m_Versus.GetScore(last) > before) {
				m_Toys->Spawn(TOY_SCORE, GetBodyPoint(last, 1.25f), GetToyColor(last), last);
			}
		}
		else if (event == DUMMY_EVENT_RESPAWN && m_Rule == GAME_RULE_GAME && !m_Tutorial) RespawnAtSafePoint(i);
		if (event == DUMMY_EVENT_RESPAWN) {
			// 復活した所へ、上から光の柱を降ろし、足元に輪を広げる。
			const PARTICLE_COLOR color = GetEffectColor(i);
			const VEC3 feet = GetBodyPoint(i, 0.0f);
			SpawnEffect(EFFECT_PILLAR_RESPAWN, { feet.X, feet.Y + RESPAWN_PILLAR_HEIGHT, feet.Z }, { 0.0f, -1.0f, 0.0f }, &color);
			SpawnEffect(EFFECT_FEET_RING, feet, { 0.0f, 1.0f, 0.0f }, &color);
			SePlayAt(SE_MOVE_RESPAWN, feet, i, -1, 0.56f);
			SePlayAt(SE_MOVE_REBUILD, feet, i);
		}
		else if (wasInvincible && !m_Fighters[i].IsInvincible() && m_Fighters[i].IsActive()) {
			SpawnBodyEffect(i, EFFECT_SPARKLE, GetBodyPoint(i, HIT_EFFECT_HEIGHT), { 0.0f, 1.0f, 0.0f });
			SePlayAt(SE_INVINCIBLE_END, GetBodyPoint(i, HIT_EFFECT_HEIGHT), i);
		}
		UpdateDamageEffects(i, dt);
		SpawnMoveEffects(i);
#ifdef _DEBUG
		if (event == DUMMY_EVENT_OUT || event == DUMMY_EVENT_RESPAWN) {
			hal::dout << "体" << i + 1 << (event == DUMMY_EVENT_OUT ? "：場外" : "：復活（0%）");
			if (event == DUMMY_EVENT_OUT) {
				// 下の線・天井の線・横の壁のどれで場外になったかと、その場所。
				const VEC3& out = m_Fighters[i].GetOutPosition();
				hal::dout << (StageCalcIsOut(m_Stage->GetStage(), out.Y) ? "（下の線）" : StageCalcIsTopOut(m_Stage->GetStage(), out.Y) ? "（天井の線）" : "（横の壁）")
					<< " x " << out.X << " y " << out.Y << " z " << out.Z;
			}
			hal::dout << std::endl;
		}
#endif
	}
	UpdateEscape();
	// 燃えた分の % は、燃やした人の攻撃として記録する（場外にしたらその人の得点）。
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const STATUS_STEP status = m_Fighters[i].StepStatus(GameTimeGetDeltaTime());
		if (status.Damage <= 0.0f) continue;
		m_Fighters[i].AddDamage(status.Damage);
		if (status.Attacker >= 0 && m_Versus.IsOpponent(status.Attacker, i)) m_Versus.RecordAttack(status.Attacker, i);
	}
	PushBodies();
}

// 体の更新後、掴まれている人の入力だけを使って連打を数える。
void FighterManager::UpdateEscape()
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		Fighter& fighter = m_Fighters[i];
		if (fighter.IsInHitstop()) continue; // ヒットストップで止まっている間は連打を数えない
		if (!fighter.IsHeld()) {
			m_Escapes[i].Reset();
			continue;
		}
		const int presses = int(fighter.IsTrigger(ACTION_JUMP)) + int(fighter.IsTrigger(ACTION_ARM_LEFT))
			+ int(fighter.IsTrigger(ACTION_ARM_RIGHT)) + int(fighter.IsTrigger(ACTION_DASH));
		const ACTION_AXIS move = fighter.GetMoveInput();
		if (!m_Escapes[i].Step(presses, sqrtf(move.X * move.X + move.Y * move.Y), fighter.GetPercent())) continue;
		for (int holder = 0; holder < FIGHTER_COUNT; ++holder) {
			if (fighter.IsHeldBy(holder)) {
				KeepHeldOutOfWall(i);
				fighter.Release(holder); // ダメージも吹っ飛びも足さず、その場で離す。
				SePlayAt(SE_TENTACLE_RECOIL, GetBodyPoint(i, HIT_EFFECT_HEIGHT), i, holder, 0.53f);
				SePlayAt(SE_ESCAPED, GetBodyPoint(i, HIT_EFFECT_HEIGHT), i, holder);
				m_Escapes[i].Reset();
				break;
			}
		}
	}
}

void FighterManager::RespawnAtSafePoint(int slot)
{
	const STAGE& stage = m_Stage->GetStage();
	const VEC3 center{ stage.CenterX, stage.TopY, stage.CenterZ };
	VEC3 points[ISLAND_RESPAWN_COUNT + STAGE_PLATFORM_MAX];
	int pointCount = 0;
	if (stage.SpawnCount > 0) {
		// 対戦マップの復活先は P1〜P4 の4点だけ（台帳の順に候補へ渡す）。
		for (int i = 0; i < stage.SpawnCount; ++i) points[pointCount++] = stage.Spawns[i];
	}
	else {
		for (const VEC3& offset : ISLAND_RESPAWN_OFFSETS) points[pointCount++] = Vec3Add(center, Vec3Scale(offset, m_MapScale));
		// ダミー CPU は高台には出さず、低い浮島の上だけから選ぶ。
		const int platformCount = m_Versus.IsHuman(slot) ? stage.PlatformCount : 0;
		for (int i = 0; i < platformCount; ++i) {
			const STAGE_PLATFORM& platform = stage.Platforms[i];
			points[pointCount++] = { platform.CenterX, platform.TopY, platform.CenterZ };
		}
	}

	VEC3 opponents[FIGHTER_COUNT - 1];
	int opponentCount = 0;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (i == slot || !m_Fighters[i].IsActive()) continue;
		const XMFLOAT3 position = m_Fighters[i].GetPosition();
		opponents[opponentCount++] = { position.x, position.y, position.z };
	}

	const int point = m_Spawn.ChoosePoint(points, pointCount, opponents, opponentCount, SPAWN_SAFE_DISTANCE);
	if (point < 0) return;
	// 試合開始と同じく内側を向いて立つ（対戦マップは原点、浮島は中心。真上で決まらなければ開始の向きのまま）。
	const VEC3 look = stage.SpawnCount > 0 ? VEC3{ 0.0f, 0.0f, 0.0f } : center;
	m_Fighters[slot].TeleportFacing(points[point], CameraCalcYawTo(points[point], look, m_Fighters[slot].GetYaw()));
}

void FighterManager::PushBodies()
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		for (int j = i + 1; j < FIGHTER_COUNT; ++j) {
			Fighter& a = m_Fighters[i];
			Fighter& b = m_Fighters[j];
			if (!a.CanPushBodies() || !b.CanPushBodies() || a.IsPulled() || b.IsPulled()) continue;
			const XMFLOAT3 pa = a.GetPosition(), pb = b.GetPosition();
			VEC3 first{ pa.x, pa.y, pa.z }, second{ pb.x, pb.y, pb.z };
			if (VersusCalcPushBodies(first, second, a.IsHuman(), b.IsHuman(), a.GetBody().Radius, a.GetHeight())) {
				// 押された横の分は、地形の側面（仕分け台・屋根など）で止める。押し込まれて台の中に入らないように。
				const STAGE& stage = m_Stage->GetStage();
				StageCalcMoveBody(stage, pa.x, first.Y, pa.z, first.X - pa.x, first.Z - pa.z, a.IsOnGround(), first.X, first.Z);
				StageCalcMoveBody(stage, pb.x, second.Y, pb.z, second.X - pb.x, second.Z - pb.z, b.IsOnGround(), second.X, second.Z);
				a.SetPosition({ first.X, first.Y, first.Z });
				b.SetPosition({ second.X, second.Y, second.Z });
			}
		}
	}
}

void FighterManager::UpdateFacing()
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (m_Versus.IsHuman(i) && m_Cameras[i] != nullptr && m_Arms[i] != nullptr) {
			m_Fighters[i].UpdateFacing(*m_Cameras[i], *m_Arms[i], *this, i);
		}
	}
}

void FighterManager::UpdateAnimation()
{
	const float dt = GameTimeGetDeltaTime();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (!m_Fighters[i].IsInHitstop()) m_Fighters[i].UpdateAnimation(m_Arms[i], dt);
	}
}

void FighterManager::Draw(int target) const
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) m_Fighters[i].Draw(i == target);
}

bool FighterManager::IsActive(int index) const
{
	return index >= 0 && index < FIGHTER_COUNT && m_Fighters[index].IsActive();
}

float FighterManager::GetPercent(int index) const
{
	return index >= 0 && index < FIGHTER_COUNT ? m_Fighters[index].GetPercent() : 0.0f;
}

TENTACLE_TARGET FighterManager::GetTarget(int index, int self) const
{
	if (!m_Versus.IsOpponent(self, index) || !IsActive(index)) return {};
	const Fighter& fighter = m_Fighters[index];
	return { fighter.GetBody(), !fighter.IsHeld() };
}

TENTACLE_TARGET FighterManager::GetMeleeTarget(int index, int self) const
{
	if (!m_Versus.IsOpponent(self, index) || !IsActive(index)) return {};
	return { m_Fighters[index].GetBody(), true };
}

bool FighterManager::CanAttack(int index, int attacker)
{
	if (!m_Versus.IsOpponent(attacker, index) || !IsActive(attacker) || !IsActive(index)) return false;
	// 復活したあとの無敵時間中は攻撃を受けない。
	if (m_Fighters[index].IsInvincible()) return false;
	// 防がれた攻撃（刀のワープ中など）は効かない（No.80）。燃える % と投げ（Release）はここを通らない。
	return !IsGuarded(index, attacker);
}

void FighterManager::StartHitstop(int index, int frames, bool shake)
{
	if (index < 0 || index >= FIGHTER_COUNT) return;
	m_Fighters[index].StartHitstop(frames, shake);
}

void FighterManager::AddShake(int index, float strength)
{
	if (index < 0 || index >= FIGHTER_COUNT || strength <= 0.0f) return;
	m_PendingShake[index] = fminf(1.0f, m_PendingShake[index] + strength); // カメラの揺れも上限 1
}

void FighterManager::SpawnEffect(EFFECT_ID id, const VEC3& position, const VEC3& direction, const PARTICLE_COLOR* tint)
{
	if (m_Effects != nullptr) m_Effects->Spawn(id, position, direction, tint);
}

void FighterManager::SpawnBodyEffect(int slot, EFFECT_ID id, const VEC3& position, const VEC3& direction, const PARTICLE_COLOR* tint)
{
	if (m_Effects != nullptr) m_Effects->Spawn(id, position, direction, tint, slot);
}

void FighterManager::SpawnArmBreak(const VEC3& position, const PARTICLE_COLOR& color)
{
	if (m_Toys) m_Toys->Spawn(TOY_BREAK, position, color);
}

void FighterManager::SpawnGimmickToy(const VEC3& feet)
{
	if (m_Toys) m_Toys->Spawn(TOY_GIMMICK, feet, { 1, 1, 1, 1 });
}

void FighterManager::SpawnCapsuleToy(const VEC3& center, const XMFLOAT4& color, int slot)
{
	if (m_Toys) m_Toys->Spawn(slot < 0 ? TOY_CAPSULE : TOY_PICKUP, center, { color.x, color.y, color.z, color.w }, slot);
}

void FighterManager::SpawnToyDust(const VEC3& position, const PARTICLE_COLOR& color)
{
	if (m_Toys) m_Toys->Spawn(TOY_DUST, position, color);
}

void FighterManager::SpawnToyDustRing(const VEC3& center, const PARTICLE_COLOR& color)
{
	if (m_Toys) m_Toys->Spawn(TOY_DUST_RING, center, color);
}

void FighterManager::FlushDamageEffects()
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (m_Fighters[i].TakeDamageEffect() && IsActive(i) && m_Toys) {
			m_Toys->Spawn(TOY_DAMAGE, GetBodyPoint(i, HIT_EFFECT_HEIGHT), GetToyColor(i));
		}
	}
}

VEC3 FighterManager::GetBodyPoint(int index, float heightRate) const
{
	const XMFLOAT3 feet = m_Fighters[index].GetPosition();
	return { feet.x, feet.y + m_Fighters[index].GetHeight() * heightRate, feet.z };
}

PARTICLE_COLOR FighterManager::GetEffectColor(int index) const
{
	const XMFLOAT4 color = Fighter::GetPlayerColor(index);
	return { color.x, color.y, color.z, color.w };
}

PARTICLE_COLOR FighterManager::GetToyColor(int index) const
{
	const XMFLOAT4 color = m_Fighters[index].GetBaseColor();
	return { color.x, color.y, color.z, color.w };
}

void FighterManager::SpawnMoveEffects(int index)
{
	const int events = m_Fighters[index].GetMoveEvents();
	if (events == 0 || !m_Fighters[index].IsActive()) return;
	const VEC3 feet = GetBodyPoint(index, DUST_HEIGHT);
	const bool landingDust = m_Arms[index] == nullptr || !m_Arms[index]->ReplacesLandingDust();
	if ((events & FIGHTER_MOVE_JUMP) || ((events & FIGHTER_MOVE_LAND) && landingDust)) SpawnEffect(EFFECT_DUST_RING, feet, { 0.0f, 1.0f, 0.0f });
	if (events & FIGHTER_MOVE_JUMP) SePlayAt(SE_MOVE_JUMP, feet, index);
	if (events & FIGHTER_MOVE_LAND) SePlayAt(SE_MOVE_LAND, feet, index);
	if (events & FIGHTER_MOVE_LAND_HEAVY) {
		if (landingDust) SpawnEffect(EFFECT_DUST_RING_LARGE, feet, { 0.0f, 1.0f, 0.0f });
		AddShake(index, SHAKE_HEAVY_LAND);
		SePlayAt(SE_MOVE_LAND_HEAVY, feet, index);
	}
	if (events & FIGHTER_MOVE_AIR_JUMP) {
		SpawnEffect(EFFECT_AIR_RING, GetBodyPoint(index, AIR_RING_HEIGHT), { 0.0f, 1.0f, 0.0f });
		SePlayAt(SE_MOVE_AIR_JUMP, feet, index);
	}
	if (events & (FIGHTER_MOVE_DASH | FIGHTER_MOVE_AIR_DASH)) SePlayAt(SE_MOVE_DASH, feet, index);
	const VEC3& dash = m_Fighters[index].GetDashDirection();
	// 地上のダッシュは足元から後ろへ土ぼこり、空中のダッシュは後ろに空気の輪。
	if (events & FIGHTER_MOVE_DASH) SpawnEffect(EFFECT_DUST_KICK, feet, { -dash.X, 0.35f, -dash.Z });
	if (events & FIGHTER_MOVE_AIR_DASH) SpawnEffect(EFFECT_AIR_RING, GetBodyPoint(index, AIR_DASH_HEIGHT), dash);
	if (events & FIGHTER_MOVE_WALL_HIT) {
		SpawnEffect(EFFECT_DUST_RING_LARGE, GetBodyPoint(index, HIT_EFFECT_HEIGHT), { 0.0f, 1.0f, 0.0f });
		SpawnEffect(EFFECT_HIT_SPARK_MEDIUM, GetBodyPoint(index, HIT_EFFECT_HEIGHT), { 0.0f, 1.0f, 0.0f });
		StartHitstop(index, WALL_HIT_HITSTOP_FRAMES, true);
		AddShake(index, SHAKE_WALL_HIT);
		SePlayAt(SE_HIT_WALL, GetBodyPoint(index, HIT_EFFECT_HEIGHT), index);
	}
}

void FighterManager::UpdateDamageEffects(int index, float dt)
{
	// 強く吹っ飛んでいる間は、体の後ろに煙の尾を残す（% が高いほど濃く）。
	const Fighter& fighter = m_Fighters[index];
	// 決め手で飛んでいる印は、着地したら（吹っ飛びが終わったら）消す。
	if (!fighter.IsActive() || !fighter.IsLaunched()) m_FinishLaunched[index] = false;
	if (fighter.IsActive() && fighter.IsLaunched() && fighter.GetSpeed() > TRAIL_SPEED) {
		m_TrailSeconds[index] -= dt;
		if (m_TrailSeconds[index] <= 0.0f) {
			m_TrailSeconds[index] = fighter.GetPercent() >= 100.0f ? TRAIL_SECONDS * 0.5f : TRAIL_SECONDS;
			const VEC3 point = GetBodyPoint(index, HIT_EFFECT_HEIGHT);
			SpawnEffect(EFFECT_TRAIL_SMOKE, point, { 0.0f, 1.0f, 0.0f });
			// 決め手で飛んでいる間は、尾を濃くして金色の火花も散らす（No.272）。
			if (m_FinishLaunched[index]) {
				m_TrailSeconds[index] *= FINISH_TRAIL_RATE;
				SpawnEffect(EFFECT_FINISH_TRAIL, point, { 0.0f, 1.0f, 0.0f });
			}
		}
	}
	else m_TrailSeconds[index] = 0.0f;
	const DAMAGE_SMOKE smoke = DamageColorCalcSmoke(m_Fighters[index].GetPercent());
	if (smoke == DAMAGE_SMOKE_NONE || !m_Fighters[index].IsActive()) {
		m_SmokeSeconds[index] = 0.0f;
		return;
	}
	m_SmokeSeconds[index] -= dt;
	if (m_SmokeSeconds[index] > 0.0f) return;
	const bool black = smoke == DAMAGE_SMOKE_BLACK;
	m_SmokeSeconds[index] = black ? SMOKE_BLACK_SECONDS : SMOKE_GRAY_SECONDS;
	const VEC3 point = GetBodyPoint(index, SMOKE_HEIGHT);
	SpawnEffect(black ? EFFECT_SMOKE_BLACK : EFFECT_SMOKE_GRAY, point, { 0.0f, 1.0f, 0.0f });
	if (black && ++m_SmokeCount[index] % SMOKE_SPARK_EVERY == 0) SpawnEffect(EFFECT_SPARK_TINY, point, { 0.0f, 1.0f, 0.0f });
}

// 当たった所（当てられた人の胸の、当てた人の側）に、強さに合わせた火花・輪・光の筋を出す。
void FighterManager::SpawnHitEffects(int index, int attacker, const VEC3& direction, int frames)
{
	const XMFLOAT3 feet = m_Fighters[index].GetPosition();
	VEC3 point{ feet.x, feet.y + m_Fighters[index].GetHeight() * HIT_EFFECT_HEIGHT, feet.z };
	const XMFLOAT3 from = m_Fighters[attacker].GetPosition();
	const VEC3 toward{ from.x - feet.x, 0.0f, from.z - feet.z };
	const float length = Vec3Length(toward);
	if (length > 1.0e-4f) point = Vec3Add(point, Vec3Scale(toward, HIT_EFFECT_FORWARD / length));
	// どの腕でも鳴る被弾の音（腕ごとの当たりの音に重ねる）。強い一撃は風を切る音、決め手は低い「ドンッ」も重ねる。
	if (frames >= HITSTOP.HeavyFrames) {
		SpawnEffect(EFFECT_HIT_SPARK_HEAVY, point, direction);
		SpawnEffect(EFFECT_HIT_RING_LARGE, point, direction);
		SePlayAt(SE_HIT_HEAVY, point, attacker, index);
		if (frames < HITSTOP.FinishFrames) SePlayAt(SE_HIT_LAUNCH, point, attacker, index);
		if (frames >= HITSTOP.FinishFrames) {
			SpawnEffect(EFFECT_FINISH_STREAK, point, direction);
			SePlayAt(SE_HIT_FREEZE, point, attacker, index, 0.56f);
			SePlayAt(SE_HIT_SUB, point, attacker, index);
			SePlayAt(SE_HIT_ROCKET, point, attacker, index, 0.44f);
		}
	}
	else if (frames >= HITSTOP.MediumFrames) {
		SpawnEffect(EFFECT_HIT_SPARK_MEDIUM, point, direction);
		SpawnEffect(EFFECT_HIT_RING, point, direction);
		SePlayAt(SE_HIT_MEDIUM, point, attacker, index);
	}
	else {
		SpawnEffect(EFFECT_HIT_SPARK_LIGHT, point, direction);
		SePlayAt(SE_HIT_LIGHT, point, attacker, index);
	}
}

void FighterManager::AddScreenFlash(int index, const SCREEN_FLASH& flash)
{
	if (index < 0 || index >= FIGHTER_COUNT) return;
	m_PendingFlash[index].Edge = fminf(1.0f, m_PendingFlash[index].Edge + flash.Edge);
	m_PendingFlash[index].Full = fminf(1.0f, m_PendingFlash[index].Full + flash.Full);
	m_PendingFlash[index].Lines = fminf(1.0f, m_PendingFlash[index].Lines + flash.Lines);
}

SCREEN_FLASH FighterManager::TakeScreenFlash(int index)
{
	if (index < 0 || index >= FIGHTER_COUNT) return {};
	const SCREEN_FLASH flash = m_PendingFlash[index];
	m_PendingFlash[index] = {};
	return flash;
}

float FighterManager::TakeShake(int index)
{
	if (index < 0 || index >= FIGHTER_COUNT) return 0.0f;
	const float shake = m_PendingShake[index];
	m_PendingShake[index] = 0.0f;
	return shake;
}

bool FighterManager::IsGuarded(int index, int attacker) const
{
	if (index < 0 || index >= FIGHTER_COUNT || attacker < 0 || attacker >= FIGHTER_COUNT || m_Arms[index] == nullptr) return false;
	const CAPSULE body = m_Fighters[index].GetBody();
	const CAPSULE from = m_Fighters[attacker].GetBody();
	return GuardCalcBlocks(m_Arms[index]->GetGuard(), Vec3Scale(Vec3Add(body.Start, body.End), 0.5f),
		Vec3Scale(Vec3Add(from.Start, from.End), 0.5f));
}

bool FighterManager::Grab(int index, int attacker)
{
	if (!CanAttack(index, attacker) || !m_Fighters[index].Grab(attacker)) return false;
	m_Escapes[index].Reset(); // 同じフレームで掴まれ直した場合も前の回数を引き継がない。
	m_Versus.RecordAttack(attacker, index);
	return true;
}

bool FighterManager::IsHeldBy(int index, int holder) const
{
	return m_Versus.IsOpponent(holder, index) && IsActive(index) && m_Fighters[index].IsHeldBy(holder);
}

float FighterManager::GetEscapeProgress(int index) const
{
	if (index < 0 || index >= FIGHTER_COUNT || !IsActive(index) || !m_Fighters[index].IsHeld()) return -1.0f;
	return m_Escapes[index].GetProgress();
}

int FighterManager::GetHeldTarget(int holder) const
{
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		if (i != holder && IsHeldBy(i, holder)) return i;
	}
	return -1;
}

void FighterManager::MoveHeld(int index, int holder, const VEC3& center)
{
	if (!IsHeldBy(index, holder)) return;
	m_Fighters[index].MoveHeld(holder, center);
}

// つかまれている人は地形を見ずに腕の先へ置かれるので、壁の中で離すと壁を通り抜けて飛ぶ（または壁の上へ上がる）。
// つかみが外れる直前に、つかんでいる人の側から見て壁に当たる手前へ戻す。
void FighterManager::KeepHeldOutOfWall(int index)
{
	const int holder = m_Fighters[index].GetHolder();
	if (!IsActive(index) || !IsActive(holder)) return;
	const XMFLOAT3 from = m_Fighters[holder].GetPosition(), to = m_Fighters[index].GetPosition();
	const float dx = to.x - from.x, dz = to.z - from.z;
	// 引き寄せている途中や、つかんだ人が復活した直後は離れているので、遠くから引き戻さない。
	if (dx * dx + dz * dz > HELD_WALL_CHECK_DISTANCE * HELD_WALL_CHECK_DISTANCE) return;
	const VEC3 safe = StageCalcSweepBody(m_Stage->GetStage(), { from.x, from.y, from.z }, { to.x, to.y, to.z });
	m_Fighters[index].SetPosition({ safe.X, safe.Y, safe.Z });
}

void FighterManager::Release(int index, int holder, bool throwTarget, const VEC3& direction, float damage, float power)
{
	if (!IsHeldBy(index, holder)) return;
	KeepHeldOutOfWall(index);
	m_Fighters[index].Release(holder);
	if (throwTarget) Launch(index, holder, direction, damage, power);
}

bool FighterManager::ApplyStatus(int index, int attacker, STATUS_TYPE type, float seconds, float value)
{
	if (type == STATUS_HIDDEN) {
		if (!IsActive(index)) return false;
		m_Fighters[index].ApplyStatus(type, seconds, value, -1);
		return true;
	}
	if (!CanAttack(index, attacker)) return false;
	m_Fighters[index].ApplyStatus(type, seconds, value, attacker);
	m_Versus.RecordAttack(attacker, index);
	return true;
}

bool FighterManager::IsHidden(int index) const
{
	return IsActive(index) && m_Fighters[index].IsStatus(STATUS_HIDDEN);
}

void FighterManager::Heal(int index, float amount)
{
	if (IsActive(index)) m_Fighters[index].Heal(amount);
}

bool FighterManager::ApplyHazard(int index, int attacker, STATUS_TYPE type, float seconds, float value, float damage)
{
	// 置いた人が復活待ちでも、残っている茨は効く。
	if (!m_Versus.IsOpponent(attacker, index) || !IsActive(index)) return false;
	m_Fighters[index].ApplyStatus(type, seconds, value, attacker);
	if (damage > 0.0f) {
		m_Fighters[index].AddDamage(damage);
		m_Versus.RecordAttack(attacker, index);
	}
	return true;
}

bool FighterManager::AddDamage(int index, int attacker, float damage)
{
	if (!CanAttack(index, attacker)) return false;
	m_Fighters[index].AddDamage(damage);
	m_Versus.RecordAttack(attacker, index);
	return true;
}

void FighterManager::Hit(int index, int attacker, const XMFLOAT3& direction, float damage, float power)
{
	if (!CanAttack(index, attacker)) return;
	KeepHeldOutOfWall(index);
	m_Fighters[index].Hit({ direction.x, direction.y, direction.z }, damage, power);
	m_Versus.BeginFlight(attacker, index, GetBodyPoint(index, 0));
	m_Versus.RecordAttack(attacker, index);
}

bool FighterManager::Launch(int index, int attacker, const VEC3& direction, float damage, float power,
	float maxHitstun, int extraVictimHitstop, float baseScale)
{
	if (!CanAttack(index, attacker)) return false;
	// つかまれている相手は、吹っ飛ばす力のある攻撃ならつかみを外して飛ばし（つかんでいる本人の攻撃でも。2026-12-07）、
	// 力のない攻撃ならダメージだけ足す。
	const bool held = m_Fighters[index].IsHeld() && power <= 0.0f;
	float speed = 0.0f;
	if (held) m_Fighters[index].AddDamage(damage);
	else {
		KeepHeldOutOfWall(index);
		speed = m_Fighters[index].Launch(direction, damage, power, maxHitstun, baseScale);
	}
	const int frames = HitstopCalcFrames(damage, speed, HITSTOP);
	// 決め手で吹っ飛んだかを覚える（場外になったときの演出に使う。弱い当たりで飛ばし直されたら消える）。
	if (!held) {
		m_Versus.BeginFlight(attacker, index, GetBodyPoint(index, 0));
		m_FinishLaunched[index] = frames >= HITSTOP.FinishFrames;
	}
	StartHitstop(index, frames + (held ? 0 : extraVictimHitstop), true);
	StartHitstop(attacker, frames, false);
	const float shake = frames >= HITSTOP.FinishFrames ? SHAKE_FINISH : frames >= HITSTOP.HeavyFrames ? SHAKE_HEAVY
		: frames >= HITSTOP.MediumFrames ? SHAKE_MEDIUM : 0.0f;
	AddShake(index, shake);
	AddShake(attacker, shake);
	if (frames >= HITSTOP.HeavyFrames) {
		const SCREEN_FLASH edge{ frames >= HITSTOP.FinishFrames ? EDGE_FLASH_FINISH : EDGE_FLASH_HEAVY, 0.0f };
		AddScreenFlash(index, edge);
		AddScreenFlash(attacker, edge);
	}
	SpawnHitEffects(index, attacker, direction, frames);
	m_Versus.RecordAttack(attacker, index);
	return true;
}

void FighterManager::Push(int index, int attacker, const VEC3& velocity)
{
	if (!CanAttack(index, attacker) || m_Fighters[index].IsHeld()) return;
	m_Fighters[index].Push(velocity);
	m_Versus.BeginFlight(attacker, index, GetBodyPoint(index, 0));
	m_Versus.RecordAttack(attacker, index);
}

#include "game/fighter.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "game/camera.h"
#include "game/arm.h"
#include "core/gametime.h"
#include "physics/cameracalc.h"
#include "render/shape.h"
#include "render/damagecolorcalc.h"
#include <limits>

// 調整用の値（従来のPlayer・DummyManagerと同じ）
static constexpr float MOVE_SPEED = 8.5f; // 2026-11-16 スピード感のため 6.0 から上げた
static constexpr float TURN_SPEED = XMConvertToRadians(720.0f);
static constexpr float JUMP_SPEED = 11.5f; // 重力と一緒に上げ、跳ぶ高さ（約1.65）は前と同じまま、短い時間で跳んで落ちる
static constexpr float GRAVITY = 40.0f;
static constexpr float MAX_FALL_SPEED = 12.0f; // 重力で落ちる速さの上限（ふつうのジャンプの着地は約 11.5 で、重力 40 では約 0.3 秒で上限に届く。場外からの復帰のため 12 のまま）
static constexpr int AIR_JUMPS = 1; // 空中でジャンプできる回数（着地で戻る）
static constexpr float AIR_CONTROL = 12.0f; // 吹っ飛び中に、移動の入力の向きへ1秒ごとに足せる横の速さ
static constexpr float DASH_SPEED = 24.0f; // ダッシュの速さ
static constexpr float DASH_SECONDS = 0.2f; // ダッシュで進み続ける秒数（約 4.8 進む）
static constexpr float DASH_COOLDOWN = 0.35f; // ダッシュが終わってから次を出せるまでの秒数
static constexpr float THORN_DASH_SCALE = 0.5f; // 茨の中のダッシュで進み続ける秒数の倍率（距離が半分）
static constexpr float STRONGEST_HELD_DAMAGE_SCALE = 1.5f; // 最強アームを持っている間、受けるダメージ%の倍率（2026-12-07）
static constexpr float STRONGEST_HELD_KNOCKBACK_SCALE = 1.3f; // 最強アームを持っている間、吹っ飛ぶ速さの倍率（2026-12-07）
static constexpr float RELEASE_TENTACLE_TAP_LOCK_SECONDS = 1.2f; // つかみが外れてから（どんな理由でも）、触手の単押しを使えない秒数（2026-12-11 に 0.7 から）
static constexpr int FLINCH_FRAMES = 2;// 吹っ飛ばされた直後に腕を使えないフレーム数（出していた腕を中断させるため。次のフレームから動ける）
static constexpr float BODY_RADIUS = 0.5f;
static constexpr float BODY_HEIGHT = 1.8f;
static constexpr float RESPAWN_SECONDS = 1.5f; // 場外に落ちてから復活するまでの秒数
static constexpr float INVINCIBLE_SECONDS = 2.0f; // 復活してから攻撃を受けない秒数（その間は体が点滅する）
static constexpr float INVINCIBLE_BLINK_SECONDS = 0.08f; // 無敵中に見える・消えるを切り替える秒数
static constexpr float RUN_SPEED_THRESHOLD = 0.25f;
static constexpr float RUN_CLIP_SPEED = 6.0f; // 走りのクリップが再生速度 1 で足をすべらせずに進む速さ（速く走ると、そのぶん速く再生する）
static constexpr float ANIMATION_BLEND_SECONDS = 0.15f;
static constexpr float FLINCH_ANIM_SECONDS = 0.33f; // 吹っ飛ばされた直後にのけぞりを見せる秒数（描画だけ）
static constexpr float HIT_BLEND_SECONDS = 0.05f; // のけぞりへ切り替えるときにつなぐ秒数
static constexpr float DASH_CLIP_SECONDS = 9.0f / 24.0f; // ダッシュのクリップを見せる秒数（飛び出し 2・進む 3・止まる 4 フレーム）
static constexpr float DASH_BLEND_SECONDS = 0.04f; // ダッシュへ切り替えるときにつなぐ秒数
// 見た目の動き（描画だけ。当たり判定と m_Yaw は変えない）
static constexpr float LEG_TURN_SPEED = XMConvertToRadians(900.0f); // 走るとき脚が進む向きへ回る速さ（体の向きより速く、脚が先に向く）
static constexpr float LEG_IDLE_TURN_SPEED = XMConvertToRadians(360.0f); // 止まっているとき脚が狙いの向きへ回る速さ
static constexpr float MAX_TWIST = XMConvertToRadians(75.0f); // 上半身を脚からねじれる角度の上限
static constexpr float BACK_RUN_ANGLE = XMConvertToRadians(110.0f); // 進む向きと狙いの差がこれを超えると後ろ走り
static constexpr float BACK_RUN_HYSTERESIS = XMConvertToRadians(10.0f);
static constexpr float LAND_SECONDS = 0.2f; // 着地の動きを見せる秒数
static constexpr float MIN_RUN_PLAY_SPEED = 0.5f; // 走りの再生速度の下限
static constexpr float LEAN_FORWARD = XMConvertToRadians(10.0f); // 全速で走ったときの前傾
static constexpr float LEAN_TURN = 0.06f; // 脚が 1 ラジアン／秒で回るときの内側への傾き（ラジアン）
static constexpr float LEAN_SIDE_MAX = XMConvertToRadians(10.0f); // 内側への傾きの上限
static constexpr float LEAN_RATE = 8.0f; // 傾きが目標へ近づく速さ（1秒あたりの割合）
// 1P赤・2P青・3P水色・4P黄。赤と緑は色弱の人に見分けにくいので緑は使わない
// （1型・2型・3型の色覚の見え方に直しても、どの2色も色差 ΔE が 40 以上離れる組）。
static constexpr XMFLOAT4 PLAYER_COLORS[FIGHTER_COUNT] = {
	{ 0.95f, 0.2f, 0.2f, 1.0f }, { 0.15f, 0.4f, 1.0f, 1.0f },
	{ 0.4f, 0.95f, 1.0f, 1.0f }, { 1.0f, 0.9f, 0.2f, 1.0f }
};
static constexpr float TARGET_MARKER_RADIUS = 0.16f;
static constexpr float TARGET_MARKER_HEIGHT = 0.2f;
static constexpr XMFLOAT4 DUMMY_COLOR{ 0.35f, 0.55f, 0.95f, 1.0f };
static constexpr XMFLOAT4 TARGET_COLOR{ 1.0f, 0.55f, 0.15f, 1.0f };
static constexpr XMFLOAT4 LAUNCHED_COLOR{ 0.95f, 0.85f, 0.3f, 1.0f };
static constexpr float STATUS_MARKER_RADIUS = 0.1f; // 頭の上の状態異常の球
static constexpr float STATUS_MARKER_HEIGHT = 0.5f;
static constexpr float STATUS_MARKER_GAP = 0.22f;
static constexpr XMFLOAT4 STATUS_COLORS[STATUS_COUNT] = {
	{ 1.0f, 0.95f, 0.2f, 1.0f }, { 0.5f, 0.85f, 1.0f, 1.0f }, { 1.0f, 0.45f, 0.1f, 1.0f }, { 0.35f, 0.75f, 0.25f, 1.0f },
	{ 0.6f, 0.6f, 0.6f, 1.0f }
}; // しびれ・遅い・燃える・茨・隠れる（隠れるは描かない）
// しびれ中の見た目（描画だけ。当たり判定・攻撃の起点は動かさない）
static constexpr float STUN_SHAKE_WIDTH = 0.08f; // 体が左右に震える幅
static constexpr float STUN_SHAKE_SPEED = 70.0f; // 震える速さ（ラジアン／秒。約 11 回／秒）
static constexpr float RECOVERY_SWAY_WIDTH = 0.11f; // 大きな技の後隙の間、体が左右に揺れる幅（描画だけ）
static constexpr float RECOVERY_SWAY_COUNT = 10.0f; // 後隙の間に左右へ往復する回数
static constexpr float HITSTOP_SHAKE_WIDTH = 0.12f; // ヒットストップ中に当てられた人が震える幅（描画だけ）
static constexpr float HITSTOP_SHAKE_SPEED = 110.0f; // その速さ（ラジアン／秒）
// % が高いほど体に混ぜる、焦げたような暗い色（描画だけ）。赤にすると 1P の赤い体では変化が見えず、
// 色弱の人にも分かりにくいので、色ではなく明るさで伝える。
static constexpr XMFLOAT4 DAMAGE_TINT_COLOR{ 0.12f, 0.1f, 0.1f, 1.0f };
static constexpr float DAMAGE_BLINK_AMOUNT = 0.2f; // 150% 以上で、暗さを点滅させて足す量
static constexpr float DAMAGE_BLINK_SPEED = 10.0f; // その点滅の速さ（ラジアン／秒）
// 動きのエフェクト（plan/11 の 2-4。見た目だけ）
static constexpr float HEAVY_LAND_AIR_SECONDS = 0.9f; // これより長く宙にいてから着地したら「重い着地」（ふつうのジャンプは約 0.6 秒）
static constexpr float GHOST_SECONDS = 0.18f; // ダッシュの残像が消えるまでの秒数
static constexpr int GHOST_EVERY_FRAMES = 3; // ダッシュ中に残像を置く間隔（フレーム）
static constexpr float GUIDE_GHOST_BRIGHT = 2.2f; // 技の案内で見せる薄い姿の明るさの倍率（陰でも見えるように）
static constexpr float GHOST_ALPHA = 0.35f; // 置いたときの残像の濃さ
static constexpr float WALL_HIT_SPEED = 8.0f; // 吹っ飛び中にこれより速く横へ飛んでいて
static constexpr float WALL_HIT_KEEP = 0.35f; // 1フレームで横の速さがこの割合より下に落ちたら「壁にぶつかった」
static constexpr int STUN_STAR_COUNT = 3; // 頭の上を回る星の数
static constexpr float STUN_STAR_RADIUS = 0.09f; // 星の球の半径
static constexpr float STUN_STAR_ORBIT = 0.4f; // 星が回る輪の半径
static constexpr float STUN_STAR_HEIGHT = 0.3f; // 星の輪の、頭の上からの高さ
static constexpr float STUN_STAR_BOB = 0.06f; // 星が上下に揺れる幅
static constexpr float STUN_STAR_SPIN = 7.0f; // 星が回る速さ（ラジアン／秒）
static constexpr float KNOCKBACK_BASE_SPEED = 4.0f;
static constexpr float KNOCKBACK_GROWTH = 0.06f; // 100% で今までの 50% と同じ速さ（2026-11-12、管理者）
static constexpr float KNOCKBACK_ANGLE = XMConvertToRadians(30.0f);
static constexpr float KNOCKBACK_AIR_DRAG = 0.5f;
static constexpr float KNOCKBACK_FRICTION = 20.0f;
static constexpr float KNOCKBACK_STOP_SPEED = 0.5f;
static constexpr float KNOCKBACK_GRAVITY = 25.0f; // 吹っ飛び中の重力（移動の重力を上げても、飛ぶ距離・KOのしやすさを変えない）
static constexpr float KNOCKBACK_MOVE_SPEED = 6.0f; // 吹っ飛び中に動ける速さの上限（移動の速さを上げても、吹っ飛びへの逆らいやすさを変えない）
static constexpr float HITSTUN_PER_PERCENT = 0.005f; // 吹っ飛ばされてから何もできない秒数の、ダメージ 1% あたりの長さ（100% で 0.5 秒）

KNOCKBACK_PARAMS Fighter::KnockbackParams() const
{
	return { KNOCKBACK_BASE_SPEED, KNOCKBACK_GROWTH, KNOCKBACK_ANGLE,
		KNOCKBACK_AIR_DRAG, KNOCKBACK_FRICTION, KNOCKBACK_STOP_SPEED, KNOCKBACK_GRAVITY,
		MAX_FALL_SPEED, AIR_CONTROL, KNOCKBACK_MOVE_SPEED, HITSTUN_PER_PERCENT };
}

XMFLOAT4 Fighter::GetPlayerColor(int slot)
{
	return slot >= 0 && slot < FIGHTER_COUNT ? PLAYER_COLORS[slot] : XMFLOAT4{ 1.0f, 1.0f, 1.0f, 1.0f };
}

void Fighter::Initialize(const Stage& stage, int slot, int device, const VEC3& spawn, const SkinnedModel* models)
{
	m_Stage = &stage;
	m_Slot = slot;
	m_Device = device;
	m_Spawn = spawn;
	m_Models = models;
	m_Input = {};
	m_PreviousInput = {};
	Reset();
}

void Fighter::SetCharacter(CHARACTER_TYPE character)
{
	if (m_Character == character) return;
	m_Character = character;
	if (m_Models) m_Models[m_Character].Reset(m_Pose);
}

void Fighter::PlaceAtSpawn()
{
	PlaceAt(m_Spawn, m_SpawnYaw);
}

void Fighter::PlaceAt(const VEC3& feet, float yaw)
{
	m_Body = {};
	m_Body.SetPosition(feet);
	m_Body.SetOnGround(true);
	m_Percent = 0.0f;
	m_DamageEffectPending = false;
	m_Yaw = yaw;
	m_Launched = false;
	m_Boosted = false;
	m_FlinchFrames = 0;
	m_HitstunTime = 0.0f;
	m_Dash.Reset();
	m_HeldBy = -1;
	m_TentacleTapLockTime = 0.0f;
	m_Pulled = false;
	m_ArmActiveHands = 0;
	m_Status.Reset();
	m_Models[m_Character].Reset(m_Pose);
	m_Motion.Reset(m_Yaw);
	m_LaunchAnimElapsed = (std::numeric_limits<float>::max)(); // 復活時はのけぞらせない。
	m_InvincibleTime = 0.0f;
	m_DashAnimElapsed = -1.0f;
	m_Hitstop.Reset();
	m_Frozen = false;
	m_AirSeconds = 0.0f;
	for (float& age : m_GhostAges) age = GHOST_SECONDS;
	m_GhostRequested = false;
	m_HitstopShake = false;
}

void Fighter::Reset()
{
	m_Life.Reset();
	m_ArmBodyMotion = false;
	m_Respawned = false;
	PlaceAtSpawn();
	m_KoBy = -1;
}

ACTION_AXIS Fighter::GetMoveInput() const
{
	return ActionCalcPlayerMove(m_Input);
}

float Fighter::GetFreeAimYaw(float cameraYaw) const
{
	const ACTION_AXIS move = GetMoveInput();
	return PlayerCalcFreeAimYaw(m_Yaw, move.X, move.Y, cameraYaw);
}

ACTION_AXIS Fighter::GetLookInput() const
{
	return ActionCalcPlayerLook(m_Input);
}

bool Fighter::IsPress(ACTION action) const
{
	return ActionCalcPlayerPress(m_Input, action);
}

bool Fighter::IsTrigger(ACTION action) const
{
	if (m_Frozen) return false; // 止まっている間は押した瞬間を使わず、動き出したフレームに回す
	return ActionCalcPlayerTrigger(m_Input, m_PreviousInput, action);
}

void Fighter::SetInput(const PLAYER_INPUT& current, const PLAYER_INPUT& previous)
{
	m_Input = IsHuman() ? current : PLAYER_INPUT{};
	// ヒットストップ中は前の入力を止まる前のままにし、止まっている間に押したボタンを動き出したフレームで押した瞬間にする。
	if (m_Frozen) return;
	m_PreviousInput = IsHuman() ? previous : PLAYER_INPUT{};
}

DUMMY_EVENT Fighter::Update(const Camera* camera, const ArmManager* arms)
{
	m_Respawned = false;
	m_MoveEvents = 0;
	// 最強アームを持っている人は、このフレームに受ける攻撃で、ダメージと吹っ飛びが増える。
	m_StrongestHeld = arms != nullptr && (arms->IsUnbreakable(0) || arms->IsUnbreakable(1));
	m_Frozen = m_Hitstop.Step();
	if (m_Frozen) return DUMMY_EVENT_NONE;
	m_ArmBodyMotion = false;
	m_HitstopShake = false;
	const float dt = GameTimeGetDeltaTime();
	if (m_InvincibleTime > 0.0f) m_InvincibleTime = fmaxf(0.0f, m_InvincibleTime - dt);
	if (m_TentacleTapLockTime > 0.0f) m_TentacleTapLockTime = fmaxf(0.0f, m_TentacleTapLockTime - dt);
	const STAGE& stage = m_Stage->GetStage();
	if (m_FlinchFrames > 0) --m_FlinchFrames;
	if (m_HitstunTime > 0.0f) m_HitstunTime = fmaxf(0.0f, m_HitstunTime - dt);
	// 茨の中はダッシュの距離が短い。
	const DASH_PARAMS dashParams{ DASH_SPEED, IsStatus(STATUS_THORN) ? DASH_SECONDS * THORN_DASH_SCALE : DASH_SECONDS, DASH_COOLDOWN };
	if (IsActive() && !IsHeld() && !m_Pulled) {
		PLAYER_PARAMS params{};
		params.Gravity = GRAVITY;
		params.MaxFallSpeed = MAX_FALL_SPEED;
		params.AirJumps = AIR_JUMPS;
		float moveX = 0.0f, moveZ = 0.0f;
		bool jump = false;
		bool dash = false;
		VEC3 rushVelocity{};
		// 吹っ飛ばされてから何もできない間は、移動・ジャンプ・ダッシュの入力を読まない。
		if (IsHuman() && camera != nullptr && arms != nullptr && m_HitstunTime <= 0.0f) {
			const ACTION_AXIS move = GetMoveInput();
			const float yaw = camera->GetYaw();
			moveX = cosf(yaw) * move.X + sinf(yaw) * move.Y;
			moveZ = -sinf(yaw) * move.X + cosf(yaw) * move.Y;
			params.MoveSpeed = MOVE_SPEED * arms->GetMoveScale() * m_Status.GetMoveScale();
			params.JumpSpeed = JUMP_SPEED;
			if (!m_Status.IsActive(STATUS_STUN)) {
				// 茨の中と、腕が止めている間（槍の跳躍の間）は跳べない。
				jump = IsTrigger(ACTION_JUMP) && !m_Status.IsActive(STATUS_THORN) && !arms->BlocksJump();
				rushVelocity = arms->GetRushVelocity();
				// 腕の突進中と、腕が足を止めている間（刀が空間を斬っている間など）はダッシュできない。
				dash = IsTrigger(ACTION_DASH) && rushVelocity.X == 0.0f && rushVelocity.Z == 0.0f && arms->GetMoveScale() > 0.0f && !arms->BlocksDash();
			}
		}
		// ダッシュの向きは移動の入力、入力がなければキャラの向き。
		const bool hasMove = moveX != 0.0f || moveZ != 0.0f;
		const VEC3 dashDirection = hasMove ? VEC3{ moveX, 0.0f, moveZ } : VEC3{ sinf(m_Yaw), 0.0f, cosf(m_Yaw) };
		const bool onGround = m_Body.GetOnGround();
		const int airJumpsBefore = m_Body.GetAirJumpsUsed();
		// 槍などの腕による移動も、着地と場外を調べる通常のフレームの中で進める。
		if (arms != nullptr && CanUseArms() && !m_Status.IsActive(STATUS_STUN)) {
			m_ArmBodyMotion = arms->StepBodyMotion(m_Body, *this, dt);
		}
		// 吹っ飛び中のダッシュは、吹っ飛びの速度をすべて 0 にして（吹っ飛びを終わらせて）ふつうのダッシュをする。
		if (m_Launched && dash && m_Dash.TryStart(dashDirection, onGround, dashParams, true)) {
			m_Launched = false;
			m_Boosted = false;
			m_HitstunTime = 0.0f;
			m_Body.SetVelocity({});
			CancelLaunchAnimation();
			StartDashAnimation(onGround);
			m_MoveEvents |= onGround ? FIGHTER_MOVE_DASH : FIGHTER_MOVE_AIR_DASH;
			m_DashDirection = dashDirection;
			dash = false;
		}
		if (m_ArmBodyMotion) {
			if (m_Dash.IsDashing()) {
				m_Dash.Cancel();
				m_DashAnimElapsed = -1.0f;
			}
			if (m_Launched) CancelLaunchAnimation();
			m_Launched = false;
			m_Boosted = false;
			m_Dash.Step(dt, m_Body.GetOnGround(), dashParams);
		}
		else if (m_Launched) {
			// 何もできない時間が過ぎれば、吹っ飛び中も動ける。空中ジャンプは吹っ飛びの速度を消さずに足す。
			if (m_Status.IsActive(STATUS_STUN)) moveX = moveZ = 0.0f;
			if (jump) {
				m_Body.Jump(JUMP_SPEED, AIR_JUMPS);
				CancelLaunchAnimation();
			}
			m_Dash.Step(dt, m_Body.GetOnGround(), dashParams);
			const float sideBefore = sqrtf(m_Body.GetVelocityX() * m_Body.GetVelocityX() + m_Body.GetVelocityZ() * m_Body.GetVelocityZ());
			m_Launched = KnockbackCalcStep(m_Body, dt, KnockbackParams(), stage, moveX, moveZ);
			const float sideAfter = sqrtf(m_Body.GetVelocityX() * m_Body.GetVelocityX() + m_Body.GetVelocityZ() * m_Body.GetVelocityZ());
			if (sideBefore > WALL_HIT_SPEED && sideAfter < sideBefore * WALL_HIT_KEEP && !m_Body.GetOnGround()) m_MoveEvents |= FIGHTER_MOVE_WALL_HIT;
			// ダッシュ板で飛んだときは移動なので、着地したらすべらずにふつうの歩きへ戻す。
			if (m_Boosted && m_Body.GetOnGround()) {
				m_Launched = false;
				m_Body.SetVelocity({});
			}
			if (!m_Launched) {
				m_HitstunTime = 0.0f;
				m_Boosted = false;
			}
		}
		else {
			if (dash && m_Dash.TryStart(dashDirection, onGround, dashParams, true)) {
				StartDashAnimation(onGround);
				m_MoveEvents |= onGround ? FIGHTER_MOVE_DASH : FIGHTER_MOVE_AIR_DASH;
				m_DashDirection = dashDirection;
			}
			// ジャンプを押したらダッシュをやめて跳ぶ（ダッシュのクリップもやめる）。
			if ((jump || rushVelocity.X != 0.0f || rushVelocity.Z != 0.0f) && m_Dash.IsDashing()) {
				m_Dash.Cancel();
				m_DashAnimElapsed = -1.0f;
			}
			const bool dashing = m_Dash.IsDashing();
			const VEC3 dashVelocity = m_Dash.Step(dt, onGround, dashParams);
			if (dashing) {
				// ダッシュ中は落ちない。
				rushVelocity = dashVelocity;
				m_Body.SetVelocity({ dashVelocity.X, 0.0f, dashVelocity.Z });
			}
			m_Body.Step(moveX, moveZ, jump, dt, params, stage, rushVelocity);
		}
		// 跳んだ・着地した瞬間を覚える（エフェクトに使う。見た目だけ）。
		if (jump) {
			if (onGround && !m_Body.GetOnGround()) m_MoveEvents |= FIGHTER_MOVE_JUMP;
			else if (m_Body.GetAirJumpsUsed() > airJumpsBefore) m_MoveEvents |= FIGHTER_MOVE_AIR_JUMP;
		}
		if (!onGround && m_Body.GetOnGround()) m_MoveEvents |= m_AirSeconds >= HEAVY_LAND_AIR_SECONDS ? FIGHTER_MOVE_LAND_HEAVY : FIGHTER_MOVE_LAND;
		m_AirSeconds = m_Body.GetOnGround() ? 0.0f : m_AirSeconds + dt;
	}
	else m_Dash.Step(dt, m_Body.GetOnGround(), dashParams);
	UpdateGhosts(dt);
	// 下の線より下に落ちても、横の壁や天井の線を越えても、同じ場外にする。
	const VEC3 feet{ m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() };
	const DUMMY_EVENT event = m_Life.Update(StageCalcIsRingOut(stage, feet), RESPAWN_SECONDS, dt);
	if (event == DUMMY_EVENT_OUT) {
		m_OutPosition = feet;
		ClearHeld();
		m_Pulled = false;
	}
	else if (event == DUMMY_EVENT_RESPAWN) {
		PlaceAtSpawn();
		m_Respawned = true;
		m_InvincibleTime = INVINCIBLE_SECONDS;
		m_KoBy = -1;
	}
	return event;
}

void Fighter::UpdateFacing(const Camera& camera, const ArmManager& arms, const FighterManager& fighters, int slot)
{
	// 使い始めた手を見つける（もう片手を使っている途中に始めても見つける）。
	const int activeHands = arms.GetActiveHands();
	const bool armStarted = (activeHands & ~m_ArmActiveHands) != 0;
	m_ArmActiveHands = activeHands;
	if (!CanUseArms() || m_Status.IsActive(STATUS_STUN)) return;
	if (m_Respawned) {
		m_Yaw = camera.GetYaw();
		return;
	}
	// 単押しは離したときに始まるので、押した瞬間では向きを変えない。
	// 触手でつかんでいる間は向きを止めず、腕を使っていないときと同じく歩く向きへ振り向く。
	const bool armActive = arms.LocksFacing();
	// フリーカメラでは、攻撃は画面の正面ではなく体の向き（使い始めた瞬間のスティックの向き）へ出す。
	// ソフトロックで画面に見えている相手がいれば、使い始めた瞬間にその相手の方へ向く。
	const int target = camera.GetTarget();
	if (camera.IsFreeLook()) {
		// レーザーで狙っている間（溜め・撃った直後）、狙う相手がいなければ画面の真ん中のレティクル（カメラの向き）へ向く。
		if (arms.IsAiming() && target < 0) {
			m_Yaw = camera.GetYaw();
			return;
		}
		float aimYaw = GetFreeAimYaw(camera.GetYaw());
		if (target >= 0) {
			const CAPSULE body = fighters.GetTarget(target, slot).Body;
			aimYaw = CameraCalcYawTo({ m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() }, Vec3Scale(Vec3Add(body.Start, body.End), 0.5f), m_Yaw);
		}
		m_Yaw = PlayerCalcFreeLookFacing(m_Yaw, m_Body.GetVelocityX(), m_Body.GetVelocityZ(),
			aimYaw, armActive, armStarted, TURN_SPEED, GameTimeGetDeltaTime());
		return;
	}
	float targetYaw = m_Yaw;
	if (target >= 0) {
		const CAPSULE body = fighters.GetTarget(target, slot).Body;
		const VEC3 center = Vec3Scale(Vec3Add(body.Start, body.End), 0.5f);
		targetYaw = CameraCalcYawTo({ m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() }, center, m_Yaw);
	}
	m_Yaw = PlayerCalcFacing(m_Yaw, m_Body.GetVelocityX(), m_Body.GetVelocityZ(), camera.GetYaw(),
		armActive, TURN_SPEED, GameTimeGetDeltaTime(), target >= 0, targetYaw);
}

void Fighter::UpdateAnimation(const ArmManager* arms, float dt)
{
	// 大きな技の後隙の間は、動けないことが全員に分かるよう、その場で左右に揺らす。
	const ARM_RECOVERY recovery = arms ? arms->GetRecovery() : ARM_RECOVERY{};
	m_RecoverySway = recovery.Rest > 0.0f ? sinf(XM_2PI * RECOVERY_SWAY_COUNT * (1.0f - recovery.Rest / recovery.Total)) * RECOVERY_SWAY_WIDTH : 0.0f;
	if (!IsActive() || !m_Models[m_Character].IsLoaded()) return;
	if (m_Respawned) m_Motion.Reset(m_Yaw);
	MOTION_PARAMS params;
	params.FullSpeed = RUN_CLIP_SPEED;
	params.RunThreshold = RUN_SPEED_THRESHOLD;
	params.LegTurnSpeed = LEG_TURN_SPEED;
	params.IdleTurnSpeed = LEG_IDLE_TURN_SPEED;
	params.MaxTwist = MAX_TWIST;
	params.BackAngle = BACK_RUN_ANGLE;
	params.BackHysteresis = BACK_RUN_HYSTERESIS;
	params.LandSeconds = LAND_SECONDS;
	params.MinPlaySpeed = MIN_RUN_PLAY_SPEED;
	params.LeanForward = LEAN_FORWARD;
	params.LeanTurn = LEAN_TURN;
	params.LeanSideMax = LEAN_SIDE_MAX;
	params.LeanRate = LEAN_RATE;
	params.DashClipSeconds = DASH_CLIP_SECONDS;
	MOTION_INPUT input;
	input.VelocityX = m_Body.GetVelocityX();
	input.VelocityY = m_Body.GetVelocityY();
	input.VelocityZ = m_Body.GetVelocityZ();
	input.OnGround = m_Body.GetOnGround();
	input.AimYaw = m_Yaw;
	// 吹っ飛び中に腕を使い始めたら、やられのクリップをやめる（跳ぶ・ダッシュは Update でやめる）。
	// 被弾の前から出していた腕は中断されるので、使い始めた手だけを見る。
	const int armHands = IsHuman() && arms ? arms->GetActiveHands() : 0;
	if (m_Launched && CanUseArms() && (armHands & ~m_AnimArmHands) != 0) CancelLaunchAnimation();
	m_AnimArmHands = armHands;
	const bool launchPose = m_Launched && !m_LaunchAnimCancelled;
	// 吹っ飛び中（やられのクリップを出している間）・保持中・引っぱられ中は走らせない（脚は狙いの向き、空中なら落下）。
	input.Locomotion = !launchPose && !IsHeld() && !m_Pulled;
	input.DashElapsed = m_DashAnimElapsed;
	input.DashAir = m_DashAnimAir;
	input.DashYaw = m_DashAnimYaw;
	m_Motion.Step(input, params, dt);

	// 脚は走り・ジャンプなどを続け、腕を使っている手のクリップは上半身だけに重ねる。
	SKINNED_REQUEST request;
	request.Clip = m_Motion.GetClip();
	request.Speed = m_Motion.GetPlaySpeed();
	request.Twist = m_Motion.GetTwist();
	request.ClipTime = m_Motion.GetClipTime();
	const MOTION_HIT_REACTION reaction = MotionCalcHitReaction(IsHeld(), m_Status.IsActive(STATUS_STUN),
		launchPose, m_LaunchAnimElapsed, FLINCH_ANIM_SECONDS);
	if (reaction.Active) {
		request.Clip = reaction.Clip;
		request.ClipTime = reaction.ClipTime;
		request.Speed = 1.0f;
	}
	const int hand = IsHuman() && arms ? arms->GetActiveHand() : -1;
	if (hand >= 0) {
		const ARM_BODY_CLIP attack = arms->GetBodyClip(hand);
		if (attack.Active) {
			request.Upper = AnimCalcAttackClip(attack.Kind, hand);
			request.UpperTime = attack.Time;
			request.UpperFull = attack.FullBody;
			request.UpperLegs = attack.Legs;
			if (attack.MixWeight > 0.0f) {
				request.UpperMix = AnimCalcAttackClip(attack.Mix, hand);
				request.UpperMixWeight = attack.MixWeight;
			}
			m_AttackHand = hand;
		}
		else request.Upper = hand == 0 ? SKINNED_CLIP::Left : SKINNED_CLIP::Right;
		// もう一方の手も攻撃していれば、その腕だけ自分のクリップで動かす。
		const int other = 1 - hand;
		const ARM_BODY_CLIP otherAttack = arms->GetBodyClip(other);
		if (otherAttack.Active) {
			request.Off = AnimCalcAttackClip(otherAttack.Kind, other);
			request.OffTime = otherAttack.Time;
			request.OffHand = other;
		}
	}
	const float blendSeconds = request.Clip == SKINNED_CLIP::HitFlinch ? HIT_BLEND_SECONDS
		: (request.Clip == SKINNED_CLIP::Dash || request.Clip == SKINNED_CLIP::AirDash ? DASH_BLEND_SECONDS : ANIMATION_BLEND_SECONDS);
	m_Models[m_Character].Update(m_Pose, request, dt, blendSeconds);
	// 被弾したフレームは先頭を見せ、そのあと進める。のけぞりが終われば加算を止める。
	if (dt > 0.0f && m_LaunchAnimElapsed < FLINCH_ANIM_SECONDS) m_LaunchAnimElapsed += dt;
	// ダッシュのクリップを見せ終わったら止める。
	if (m_DashAnimElapsed >= 0.0f && dt > 0.0f) {
		m_DashAnimElapsed += dt;
		if (m_DashAnimElapsed >= DASH_CLIP_SECONDS) m_DashAnimElapsed = -1.0f;
	}
}

void Fighter::CancelLaunchAnimation()
{
	m_LaunchAnimCancelled = true;
	m_LaunchAnimElapsed = (std::numeric_limits<float>::max)(); // のけぞりもやめる。
}

void Fighter::StartDashAnimation(bool onGround)
{
	m_DashAnimElapsed = 0.0f;
	m_DashAnimAir = !onGround;
	const VEC3& direction = m_Dash.GetDirection();
	m_DashAnimYaw = atan2f(direction.X, direction.Z);
}

void Fighter::Draw(bool highlighted) const
{
	if (!IsActive() || IsBlinkHidden()) return;
	// 人の体は吹っ飛び中・ターゲット中も本人の色を保つ。
	const XMFLOAT4 base = IsHuman() ? GetPlayerColor(m_Slot)
		: (m_Launched ? LAUNCHED_COLOR : (highlighted ? TARGET_COLOR : DUMMY_COLOR));
	// % が高いほど体を暗くし、150% 以上ではうっすら点滅させる（plan/11 の 2-1b。色弱でも分かるよう、色でなく明るさで見せる）。
	float tint = DamageColorCalcBodyTint(m_Percent);
	if (DamageColorCalcSmoke(m_Percent) == DAMAGE_SMOKE_BLACK) {
		tint = fminf(1.0f, tint + DAMAGE_BLINK_AMOUNT * (0.5f + 0.5f * sinf(GameTimeGetElapsed() * DAMAGE_BLINK_SPEED)));
	}
	const XMFLOAT4 color{ base.x + (DAMAGE_TINT_COLOR.x - base.x) * tint, base.y + (DAMAGE_TINT_COLOR.y - base.y) * tint,
		base.z + (DAMAGE_TINT_COLOR.z - base.z) * tint, base.w };
	if (m_Models[m_Character].IsLoaded()) {
		// ダッシュの残像：今の姿勢を、置いた場所へ薄く描く。
		const XMFLOAT3 now = GetPosition();
		for (int i = 0; i < 3; ++i) {
			if (m_GhostAges[i] >= GHOST_SECONDS) continue;
			const VEC3& at = m_GhostPositions[i];
			const XMFLOAT4 ghostColor{ color.x, color.y, color.z, GHOST_ALPHA * (1.0f - m_GhostAges[i] / GHOST_SECONDS) };
			m_Models[m_Character].Draw(m_Pose, GetModelWorld() * XMMatrixTranslation(at.X - now.x, at.Y - now.y, at.Z - now.z), ghostColor);
		}
		m_Models[m_Character].Draw(m_Pose, GetModelWorld(), base, tint);
	} else {
		const XMFLOAT3 p = GetPosition();
		const XMFLOAT3 shake = GetStunShake();
		ShapeDrawCapsule({ p.x + shake.x, p.y, p.z + shake.z }, BODY_RADIUS, BODY_HEIGHT, color);
	}
	DrawStunStars();
	int marker = 0;
	for (int type = 0; type < STATUS_HIDDEN; ++type) {
		// しびれは頭の上を回る星で見せる。
		if (type == STATUS_STUN || !m_Status.IsActive((STATUS_TYPE)type)) continue;
		const XMFLOAT3 p = GetPosition();
		ShapeDrawSphere({ p.x + STATUS_MARKER_GAP * marker++, p.y + BODY_HEIGHT + STATUS_MARKER_HEIGHT, p.z }, STATUS_MARKER_RADIUS, STATUS_COLORS[type]);
	}
	if (IsHuman() && highlighted) {
		const XMFLOAT3 p = GetPosition();
		ShapeDrawSphere({ p.x, p.y + BODY_HEIGHT + TARGET_MARKER_HEIGHT, p.z }, TARGET_MARKER_RADIUS, TARGET_COLOR);
	}
}

void Fighter::DrawGhosts(const VEC3* feet, int count, float yaw, const ARM_BODY_CLIP& clip, int hand, float alpha) const
{
	const XMFLOAT4 base = GetPlayerColor(m_Slot);
	const XMFLOAT4 color{ base.x * GUIDE_GHOST_BRIGHT, base.y * GUIDE_GHOST_BRIGHT, base.z * GUIDE_GHOST_BRIGHT, alpha };
	const SkinnedModel& model = m_Models[m_Character];
	SKINNED_POSE pose;
	SKINNED_REQUEST request;
	request.Upper = AnimCalcAttackClip(clip.Kind, hand);
	request.UpperTime = clip.Time;
	request.UpperFull = clip.FullBody;
	if (model.IsLoaded()) model.Update(pose, request, 1.0f, 0.0f); // つなぎの時間を過ぎた姿勢にする
	for (int i = count - 1; i >= 0; --i) {
		const XMFLOAT3 at{ feet[i].X, feet[i].Y, feet[i].Z };
		if (model.IsLoaded()) model.Draw(pose, GetModelBase() * XMMatrixRotationY(yaw) * XMMatrixTranslation(at.x, at.y, at.z), color);
		else ShapeDrawCapsule(at, BODY_RADIUS, BODY_HEIGHT, color);
	}
}

float Fighter::GetSpeed() const
{
	return sqrtf(m_Body.GetVelocityX() * m_Body.GetVelocityX() + m_Body.GetVelocityY() * m_Body.GetVelocityY()
		+ m_Body.GetVelocityZ() * m_Body.GetVelocityZ());
}

void Fighter::UpdateGhosts(float dt)
{
	for (float& age : m_GhostAges) age = fminf(GHOST_SECONDS, age + dt);
	const bool requested = m_GhostRequested;
	m_GhostRequested = false;
	if ((!m_Dash.IsDashing() && !requested) || !IsActive()) {
		m_GhostFrame = 0;
		return;
	}
	if (m_GhostFrame++ % GHOST_EVERY_FRAMES != 0) return;
	m_GhostPositions[m_GhostNext] = { m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() };
	m_GhostAges[m_GhostNext] = 0.0f;
	m_GhostNext = (m_GhostNext + 1) % 3;
}

// モデルをゲームの大きさ・前向き・足元が原点の形にそろえる行列。
XMMATRIX Fighter::GetModelBase() const
{
	const CHARACTER_DATA& character = CHARACTER_DATA::Get(m_Character);
	const float scale = BODY_HEIGHT / character.ModelHeight * character.BodyScale;
	return XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(character.ModelYaw)
		* XMMatrixTranslation(0.0f, -character.ModelFootY * scale, 0.0f);
}

XMMATRIX Fighter::GetModelWorld() const
{
	const XMFLOAT3 p = GetPosition();
	const XMFLOAT3 shake = GetStunShake();
	// 足元を中心に、前後・左右へ傾けてから脚の向きへ回す（上半身は骨のねじれで狙いの向きになる）。
	// RotationZ はプラスで左へ傾くので、右へ傾く値の符号を変えて渡す。
	return GetModelBase() * XMMatrixRotationX(m_Motion.GetLeanPitch()) * XMMatrixRotationZ(-m_Motion.GetLeanRoll())
		* XMMatrixRotationY(m_Motion.GetLegYaw()) * XMMatrixTranslation(p.x + shake.x, p.y, p.z + shake.z);
}

// ヒットストップで当てられた人・しびれ中・大きな技の後隙の間だけ、体を左右（体の向きに対して横）に揺らすずれ。描画だけで使う。
XMFLOAT3 Fighter::GetStunShake() const
{
	if (m_HitstopShake && (m_Frozen || m_Hitstop.GetFrames() > 0)) {
		const float side = sinf(GameTimeGetElapsed() * HITSTOP_SHAKE_SPEED) * HITSTOP_SHAKE_WIDTH;
		return { cosf(m_Yaw) * side, 0.0f, -sinf(m_Yaw) * side };
	}
	if (!m_Status.IsActive(STATUS_STUN)) return { cosf(m_Yaw) * m_RecoverySway, 0.0f, -sinf(m_Yaw) * m_RecoverySway };
	const float side = sinf(GameTimeGetElapsed() * STUN_SHAKE_SPEED) * STUN_SHAKE_WIDTH;
	return { cosf(m_Yaw) * side, 0.0f, -sinf(m_Yaw) * side };
}

// しびれ中だけ、頭の上に黄色い星を回す。
bool Fighter::IsBlinkHidden() const
{
	return m_InvincibleTime > 0.0f && fmodf(m_InvincibleTime, INVINCIBLE_BLINK_SECONDS * 2.0f) < INVINCIBLE_BLINK_SECONDS;
}

void Fighter::DrawStunStars() const
{
	if (!m_Status.IsActive(STATUS_STUN)) return;
	const XMFLOAT3 p = GetPosition();
	const float time = GameTimeGetElapsed();
	for (int i = 0; i < STUN_STAR_COUNT; ++i) {
		const float angle = time * STUN_STAR_SPIN + XM_2PI * i / STUN_STAR_COUNT;
		const float bob = sinf(angle * 2.0f) * STUN_STAR_BOB;
		ShapeDrawSphere({ p.x + cosf(angle) * STUN_STAR_ORBIT, p.y + BODY_HEIGHT + STUN_STAR_HEIGHT + bob,
			p.z + sinf(angle) * STUN_STAR_ORBIT }, STUN_STAR_RADIUS, STATUS_COLORS[STATUS_STUN]);
	}
}

float Fighter::GetAttackArm(int hand, VEC3& arm, VEC3& weapon, bool& own) const
{
	if (hand < 0 || hand > 1 || !m_Models || !m_Models[m_Character].IsLoaded()) return 0.0f;
	const bool mainClip = AnimCalcIsAttackClip(m_Pose.Upper) && m_Pose.UpperWeight > 0.0f;
	const bool offClip = m_Pose.Off != SKINNED_CLIP::Count && m_Pose.OffWeight > 0.0f && m_Pose.OffHand == hand;
	if (!mainClip && !offClip) return 0.0f;
	own = offClip || hand == m_AttackHand;
	const float weight = offClip ? m_Pose.OffWeight : m_Pose.UpperWeight;
	const SkinnedModel& model = m_Models[m_Character];
	const auto& chain = CHARACTER_DATA::Get(m_Character).ArmChains[hand];
	const XMMATRIX world = GetModelWorld();
	XMVECTOR points[4];
	for (size_t i = 0; i < chain.size(); ++i) {
		ANIM_VEC3 p{};
		if (!model.GetNodePosition(m_Pose, model.FindNode(chain[i]), p)) return 0.0f;
		points[i] = XMVector3TransformCoord(XMVectorSet(p.X, p.Y, p.Z, 1.0f), world);
	}
	const XMVECTOR toHand = XMVectorSubtract(points[2], points[0]);
	const XMVECTOR toEnd = XMVectorSubtract(points[3], points[2]);
	if (XMVectorGetX(XMVector3LengthSq(toHand)) <= 0.0f || XMVectorGetX(XMVector3LengthSq(toEnd)) <= 0.0f) return 0.0f;
	XMFLOAT3 a, b;
	XMStoreFloat3(&a, XMVector3Normalize(toHand));
	XMStoreFloat3(&b, XMVector3Normalize(toEnd));
	arm = { a.x, a.y, a.z };
	weapon = { b.x, b.y, b.z };
	return weight;
}

bool Fighter::GetArmBone(int hand, VEC3& shoulder, VEC3& direction, float& length) const
{
	if (hand < 0 || hand > 1 || !m_Models || !m_Models[m_Character].IsLoaded()) return false;
	const SkinnedModel& model = m_Models[m_Character];
	const auto& chain = CHARACTER_DATA::Get(m_Character).ArmChains[hand];
	const XMMATRIX world = GetModelWorld();
	XMVECTOR points[4];
	for (size_t i = 0; i < chain.size(); ++i) {
		ANIM_VEC3 p{};
		if (!model.GetNodePosition(m_Pose, model.FindNode(chain[i]), p)) return false;
		points[i] = XMVector3TransformCoord(XMVectorSet(p.X, p.Y, p.Z, 1.0f), world);
	}
	// 触腕は肘のない1本の腕なので、向きは上腕（肩→肘）、長さは手先までの骨の合計にする。
	length = 0.0f;
	for (size_t i = 1; i < chain.size(); ++i) length += XMVectorGetX(XMVector3Length(XMVectorSubtract(points[i], points[i - 1])));
	const XMVECTOR upper = XMVectorSubtract(points[1], points[0]);
	if (length <= 0.0f || XMVectorGetX(XMVector3LengthSq(upper)) <= 0.0f) return false;
	XMFLOAT3 s, d;
	XMStoreFloat3(&s, points[0]);
	XMStoreFloat3(&d, XMVector3Normalize(upper));
	shoulder = { s.x, s.y, s.z };
	direction = { d.x, d.y, d.z };
	return true;
}

void Fighter::GetUpperBodyAxes(VEC3& up, VEC3& forward, VEC3& right) const
{
	// GetModelWorld と同じ順で傾ける。前は狙いの向きを、傾いた上方向に直交させる。
	const XMMATRIX lean = XMMatrixRotationX(m_Motion.GetLeanPitch()) * XMMatrixRotationZ(-m_Motion.GetLeanRoll())
		* XMMatrixRotationY(m_Motion.GetLegYaw());
	const XMVECTOR u = XMVector3Normalize(XMVector3TransformNormal(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), lean));
	const XMVECTOR aim = XMVectorSet(sinf(m_Yaw), 0.0f, cosf(m_Yaw), 0.0f);
	const XMVECTOR f = XMVector3Normalize(XMVectorSubtract(aim, XMVectorScale(u, XMVectorGetX(XMVector3Dot(aim, u)))));
	const XMVECTOR r = XMVector3Cross(u, f);
	XMFLOAT3 a, b, c;
	XMStoreFloat3(&a, u);
	XMStoreFloat3(&b, f);
	XMStoreFloat3(&c, r);
	up = { a.x, a.y, a.z };
	forward = { b.x, b.y, b.z };
	right = { c.x, c.y, c.z };
}

XMFLOAT3 Fighter::GetPosition() const
{
	return { m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() };
}

void Fighter::SetPosition(const XMFLOAT3& position)
{
	m_Body.SetPosition({ position.x, position.y, position.z });
}

void Fighter::Teleport(const VEC3& position)
{
	m_Body.SetPosition(position);
	m_Body.SetVelocity({ 0.0f, m_Body.GetVelocityY(), 0.0f });
}

void Fighter::TeleportFacing(const VEC3& position, float yaw)
{
	Teleport(position);
	m_Yaw = yaw;
	m_Motion.Reset(m_Yaw);
}

void Fighter::SetPulled(bool pulled)
{
	m_Pulled = pulled;
	if (pulled) {
		m_Body.SetVelocity({});
		m_Body.SetOnGround(false);
	}
}

void Fighter::PlaceOnGround(const VEC3& feet)
{
	m_Body.SetPosition(feet);
	m_Body.SetVelocity({});
	m_Body.SetOnGround(true);
}

float Fighter::GetHeight() const
{
	return BODY_HEIGHT;
}

CAPSULE Fighter::GetBody() const
{
	return DummyCalcBodyCapsule({ m_Body.GetX(), m_Body.GetY(), m_Body.GetZ() }, BODY_RADIUS, BODY_HEIGHT);
}

bool Fighter::Grab(int holder)
{
	if (!IsActive() || IsHeld() || holder < 0 || holder >= FIGHTER_COUNT) return false;
	m_HeldBy = holder;
	m_Launched = false;
	m_HitstunTime = 0.0f;
	m_Pulled = false;
	m_Dash.Reset();
	m_Body.ResetAirJumps();
	m_Body.SetVelocity({});
	m_Body.SetOnGround(false);
	return true;
}

void Fighter::ClearHeld()
{
	if (IsHeld()) m_TentacleTapLockTime = RELEASE_TENTACLE_TAP_LOCK_SECONDS;
	m_HeldBy = -1;
}

void Fighter::MoveHeld(int holder, const VEC3& center)
{
	if (IsHeldBy(holder)) m_Body.SetPosition({ center.X, center.Y - BODY_HEIGHT * 0.5f, center.Z });
}

bool Fighter::Release(int holder)
{
	if (!IsHeldBy(holder)) return false;
	ClearHeld();
	return true;
}

void Fighter::AddDamage(float damage)
{
	const float held = m_StrongestHeld ? STRONGEST_HELD_DAMAGE_SCALE : 1.0f;
	if (!IsActive()) return;
	const float amount = damage * m_DamageScale * held;
	if (amount > 0.0f) m_DamageEffectPending = true;
	m_Percent = KnockbackCalcAddDamage(m_Percent, amount);
}

bool Fighter::TakeDamageEffect()
{
	const bool pending = m_DamageEffectPending;
	m_DamageEffectPending = false;
	return pending;
}

XMFLOAT4 Fighter::GetBaseColor() const
{
	return IsHuman() ? GetPlayerColor(m_Slot) : DUMMY_COLOR;
}

void Fighter::Heal(float amount)
{
	if (IsActive()) m_Percent = KnockbackCalcHeal(m_Percent, amount);
}

void Fighter::ApplyStatus(STATUS_TYPE type, float seconds, float value, int attacker)
{
	if (IsActive()) m_Status.Apply(type, seconds, value, attacker);
}

STATUS_STEP Fighter::StepStatus(float dt)
{
	return IsActive() ? m_Status.Step(dt) : STATUS_STEP{ 0.0f, -1 };
}

void Fighter::SetLaunchVelocity(const VEC3& velocity, float hitstun)
{
	m_Body.SetVelocity(velocity);
	m_Body.SetOnGround(false);
	ClearHeld();
	m_Pulled = false;
	m_Launched = true;
	m_Boosted = false; // 攻撃の吹っ飛びは、着地してもすべる
	m_LaunchAnimElapsed = 0.0f;
	m_LaunchAnimCancelled = false;
	m_FlinchFrames = FLINCH_FRAMES;
	m_HitstunTime = hitstun;
	m_Dash.Cancel();
}

void Fighter::Boost(const VEC3& velocity)
{
	if (!IsActive() || IsHeld()) return;
	// 吹っ飛びと同じ物理で飛ばすが、移動なのでダメージ・何もできない時間・やられの姿勢は付けない。
	m_Body.SetVelocity(velocity);
	m_Body.SetOnGround(false);
	m_Pulled = false;
	m_Launched = true;
	m_FlinchFrames = 0;
	m_HitstunTime = 0.0f;
	m_LaunchAnimElapsed = (std::numeric_limits<float>::max)();
	m_LaunchAnimCancelled = true; // ふつうの空中の姿勢のまま飛ぶ
	m_Boosted = true;
	m_Dash.Cancel();
}

float Fighter::GetBoostGravity()
{
	return KNOCKBACK_GRAVITY; // Boost は吹っ飛びと同じ物理で飛ぶ
}

void Fighter::Hit(const VEC3& direction, float damage, float power)
{
	if (!IsActive()) return;
	AddDamage(damage);
	const KNOCKBACK_PARAMS params = KnockbackParams();
	const float speed = KnockbackCalcSpeed(m_Percent, power, params) * GetKnockbackScale();
	SetLaunchVelocity(KnockbackCalcVelocity(direction, speed, params), KnockbackCalcHitstun(m_Percent, params));
}

void Fighter::StartHitstop(int frames, bool shake)
{
	if (!IsActive() || frames <= 0) return;
	m_Hitstop.Start(frames);
	if (shake) m_HitstopShake = true;
}

float Fighter::GetKnockbackScale() const
{
	return m_KnockbackScale * (m_StrongestHeld ? STRONGEST_HELD_KNOCKBACK_SCALE : 1.0f);
}

float Fighter::Launch(const VEC3& direction, float damage, float power, float maxHitstun, float baseScale)
{
	if (!IsActive()) return 0.0f;
	AddDamage(damage);
	const KNOCKBACK_PARAMS params = KnockbackParams();
	const float speed = KnockbackCalcSpeed(m_Percent, power, params, baseScale) * GetKnockbackScale();
	SetLaunchVelocity(KnockbackCalcDirectedVelocity(direction, speed), fminf(maxHitstun, KnockbackCalcHitstun(m_Percent, params)));
	return speed;
}

void Fighter::Push(const VEC3& velocity)
{
	if (IsActive() && !IsHeld()) SetLaunchVelocity(velocity, 0.0f); // ダメージのない押し出しでは、何もできない時間を作らない
}

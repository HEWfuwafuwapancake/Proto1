#include <math.h>
#include "physics/playercalc.h"
#include "core/mathutil.h"

// 調整用の値
static constexpr float COYOTE_SECONDS = 0.3f;	// 足元の内の円が床から外れても、外の円に床があれば立っていられる秒数（コヨーテタイム）


float PlayerCalcFacing(float current, float moveX, float moveZ, float cameraYaw,
	bool armActive, float speed, float dt, bool hasTarget, float targetYaw)
{
	if (armActive) return WrapYaw(cameraYaw);
	if (hasTarget) return TurnYaw(current, targetYaw, speed, dt);
	if (moveX == 0.0f && moveZ == 0.0f) return current;
	return TurnYaw(current, atan2f(moveX, moveZ), speed, dt);
}

float PlayerCalcFreeAimYaw(float current, float stickX, float stickY, float cameraYaw)
{
	if (stickX == 0.0f && stickY == 0.0f) return WrapYaw(current);
	// 画面から見たスティックの向きを、カメラの向きの分だけ回してワールドの向きにする。
	return WrapYaw(cameraYaw + atan2f(stickX, stickY));
}

float PlayerCalcFreeLookFacing(float current, float moveX, float moveZ, float aimYaw,
	bool armActive, bool armStarted, float speed, float dt)
{
	if (armStarted) return WrapYaw(aimYaw);
	if (armActive) return current;
	return PlayerCalcFacing(current, moveX, moveZ, 0.0f, false, speed, dt);
}


void PlayerBodyCalc::Step(float moveX, float moveZ, bool jump, float dt,
	const PLAYER_PARAMS& params, const STAGE& stage, const VEC3& rushVelocity)
{
	// 1. 突進中は指定された横の速度を使う。通常の移動の向きは長さ 1 まで。
	if (rushVelocity.X != 0.0f || rushVelocity.Z != 0.0f) {
		m_VelocityX = rushVelocity.X;
		m_VelocityZ = rushVelocity.Z;
	}
	else {
		const float length = sqrtf(moveX * moveX + moveZ * moveZ);
		if (length > 1.0f) {
			moveX /= length;
			moveZ /= length;
		}
		m_VelocityX = moveX * params.MoveSpeed;
		m_VelocityZ = moveZ * params.MoveSpeed;
	}

	// 2. 足元の高さに足場があればふつうのジャンプ、空中では残りがあれば空中ジャンプ（地形のマップでは坂の高さへ合わせる）
	if (m_OnGround) m_OnGround = StandOnFeet(stage, 0.0f);
	if (m_OnGround) m_AirJumpsUsed = 0;
	if (jump) Jump(params.JumpSpeed, params.AirJumps);

	// 3. 重力と移動
	const float previousY = m_Y;
	if (m_OnGround) {
		m_VelocityY = 0.0f;
	} else {
		m_VelocityY = PlayerCalcFall(m_VelocityY, params.Gravity, params.MaxFallSpeed, dt);
	}
	// 横の移動は、地形の側面（足より高い段差）で止めて壁に沿わせる。
	StageCalcMoveBody(stage, m_X, m_Y, m_Z, m_VelocityX * dt, m_VelocityZ * dt, m_OnGround, m_X, m_Z);
	m_Y += m_VelocityY * dt;

	// 4. 着地（上から落ちてきて、上の面を通り過ぎたときだけ）。立っていれば坂の高さへ合わせ、床がなくなれば落ちる
	//    着地は外の円で拾う（体の円がかかった足場には乗り、足場の横に食い込んだまま落ちない）。
	float landingY;
	if (m_OnGround) {
		m_OnGround = StandOnFeet(stage, dt);
	} else if (m_VelocityY <= 0.0f && StageCalcFindLanding(stage, m_X, m_Z, previousY, m_Y, landingY, STAGE_BODY_RADIUS)) {
		m_Y = landingY;
		m_VelocityY = 0.0f;
		m_OnGround = true;
		m_AirJumpsUsed = 0;
	}
	if (!m_OnGround) m_CoyoteTime = 0.0f;
}

bool PlayerBodyCalc::StandOnFeet(const STAGE& stage, float dt)
{
	float groundY = m_Y;
	const STAGE_FEET feet = StageCalcFeet(stage, m_X, m_Y, m_Z, groundY);
	if (feet == STAGE_FEET_NONE) return false;
	m_Y = groundY;
	if (feet == STAGE_FEET_INNER) {
		m_CoyoteTime = 0.0f;
		return true;
	}
	// 外の円にだけ床がある（足場のふち）：少しの間は立ったまま歩ける。
	if (m_CoyoteTime + dt <= COYOTE_SECONDS) {
		m_CoyoteTime += dt;
		return true;
	}
	// 時間が過ぎたら、体の円が足場から外れるまで押し出して落とす（埋まらないように）。押し出せなければ立ったまま。
	float x = m_X, z = m_Z;
	if (!StageCalcPushOffEdge(stage, m_X, m_Y, m_Z, STAGE_BODY_RADIUS, x, z)) return true;
	m_X = x;
	m_Z = z;
	return false;
}

float PlayerCalcFall(float velocityY, float gravity, float maxFallSpeed, float dt)
{
	const float next = velocityY - gravity * dt;
	if (maxFallSpeed <= 0.0f) return next;
	// もう上限より速く落ちているなら、そのままにする（重力では加速しない）。
	if (velocityY <= -maxFallSpeed) return velocityY;
	return fmaxf(next, -maxFallSpeed);
}

bool PlayerBodyCalc::Jump(float jumpSpeed, int airJumps)
{
	if (!m_OnGround) {
		if (m_AirJumpsUsed >= airJumps) return false;
		++m_AirJumpsUsed;
	}
	m_VelocityY = jumpSpeed;
	m_OnGround = false;
	return true;
}

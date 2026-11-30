// physics/playercalc.h（移動・ジャンプ・重力・浮島への着地）の単体テスト
#include <math.h>
#include <gtest/gtest.h>
#include "physics/playercalc.h"

namespace Proto1Tests
{
	static constexpr float PLAYER_EPSILON = 1.0e-4f;	// float の比較で許す誤差
	static constexpr float PLAYER_DT = 1.0f / 60.0f;	// 1フレームの秒数（ゲームと同じ）

	// ゲームと同じ形の浮島（30 × 30、上の面 y = 0、下の線 y = -15）
	static STAGE MakePlayerStage(void)
	{
		STAGE stage{};
		stage.HalfWidth = 15.0f;
		stage.HalfDepth = 15.0f;
		stage.TopY = 0.0f;
		stage.Thickness = 2.0f;
		stage.OutY = -15.0f;
		return stage;
	}

	static PLAYER_PARAMS MakeParams(void)
	{
		PLAYER_PARAMS params{};
		params.MoveSpeed = 6.0f;
		params.JumpSpeed = 9.0f;
		params.Gravity = 25.0f;
		return params;
	}

	static STAGE MakePlayerStageWithHighPlatform(void)
	{
		STAGE stage = MakePlayerStage();
		stage.Platforms[0] = { -8.0f, 8.0f, 3.0f, 3.0f, 4.0f, 0.6f };
		stage.PlatformCount = 1;
		return stage;
	}

	// 地形のマップ：床（y = 0）の上に、高い実体の地形（x -5〜0、y = 3）がある。gapEnd > 0 なら、x gapEnd〜5 にも同じ高さの地形を置く
	static STAGE MakeTerrainStage(float gapEnd = 0.0f)
	{
		STAGE stage{};
		stage.HalfWidth = 20.0f;
		stage.HalfDepth = 20.0f;
		stage.OutY = -15.0f;
		stage.HasTerrain = true;
		stage.GroundBottomY = -6.0f;
		STAGE_REGION block{};
		block.MinX = -5.0f;
		block.MaxX = 0.0f;
		block.MinZ = -5.0f;
		block.MaxZ = 5.0f;
		block.BaseY = 3.0f;
		block.Solid = true;
		stage.Regions[stage.RegionCount++] = block;
		if (gapEnd > 0.0f) {
			block.MinX = gapEnd;
			block.MaxX = 5.0f;
			stage.Regions[stage.RegionCount++] = block;
		}
		STAGE_REGION floor{};
		floor.MinX = -20.0f;
		floor.MaxX = 20.0f;
		floor.MinZ = -20.0f;
		floor.MaxZ = 20.0f;
		floor.Solid = true;
		stage.Regions[stage.RegionCount++] = floor;
		return stage;
	}

	// 浮島の上の (x, z) に立っている体
	static PlayerBodyCalc MakeStandingBody(float x, float z)
	{
		PlayerBodyCalc body{};
		body.SetPosition({ x, body.GetY(), body.GetZ() });
		body.SetPosition({ body.GetX(), body.GetY(), z });
		body.SetOnGround(true);
		return body;
	}

	// ワールドの移動方向へ向く（右・左・前・斜め）。入力の長さにはよらない
	TEST(PlayerCalcTest, Facing_TurnsToWorldMoveDirection)
	{
		const float pi = 3.14159265358979323846f;
		EXPECT_NEAR(pi * 0.5f, PlayerCalcFacing(0, 1, 0, -1, false, 10, 1), PLAYER_EPSILON);
		EXPECT_NEAR(-pi * 0.5f, PlayerCalcFacing(0, -1, 0, 1, false, 10, 1), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, PlayerCalcFacing(1, 0, 1, 2, false, 10, 1), PLAYER_EPSILON);
		EXPECT_NEAR(pi * 0.25f, PlayerCalcFacing(0, 0.2f, 0.2f, 0, false, 10, 1), PLAYER_EPSILON);
	}

	// 止まっている間は、カメラが回っても最後の向きを保つ
	TEST(PlayerCalcTest, Facing_StandingStillKeepsLastYaw)
	{
		EXPECT_NEAR(0.7f, PlayerCalcFacing(0.7f, 0, 0, -1, false, 10, 1), PLAYER_EPSILON);
	}

	// ボタンを押した瞬間と、伸長・保持・収縮中は、歩く方向より画面の正面を優先する
	TEST(PlayerCalcTest, Facing_ArmImmediatelyFacesCameraAndFollowsIt)
	{
		float yaw = PlayerCalcFacing(-1, 1, 0, 0.6f, true, 0.1f, PLAYER_DT);
		EXPECT_NEAR(0.6f, yaw, PLAYER_EPSILON);
		yaw = PlayerCalcFacing(yaw, -1, 0, -0.8f, true, 0.1f, PLAYER_DT);
		EXPECT_NEAR(-0.8f, yaw, PLAYER_EPSILON);
		yaw = PlayerCalcFacing(yaw, 0, 0, 1.2f, true, 0.1f, PLAYER_DT);
		EXPECT_NEAR(1.2f, yaw, PLAYER_EPSILON);
	}

	TEST(PlayerCalcTest, Facing_LimitsTurnPerSecondAndStopsAtTarget)
	{
		EXPECT_NEAR(0.1f, PlayerCalcFacing(0, 1, 0, 0, false, 0.2f, 0.5f), PLAYER_EPSILON);
		EXPECT_NEAR(-0.1f, PlayerCalcFacing(0, -1, 0, 0, false, 0.2f, 0.5f), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, PlayerCalcFacing(0.05f, 0, 1, 1, false, 0.2f, 0.5f), PLAYER_EPSILON);
	}

	TEST(PlayerCalcTest, Facing_ReturnsToWalkingAfterArmEnds)
	{
		const float yaw = PlayerCalcFacing(0, 1, 0, 0.5f, true, 1, 0.1f);
		EXPECT_NEAR(0.6f, PlayerCalcFacing(yaw, 1, 0, -1, false, 1, 0.1f), PLAYER_EPSILON);
	}

	// ターゲットは横歩き・後ろ歩き・停止中も優先し、解除後は歩く向きへ戻る。
	TEST(PlayerCalcTest, Facing_TargetOverridesWalkingAndStanding)
	{
		EXPECT_NEAR(0.8f, PlayerCalcFacing(0, -1, 0, -1, false, 10, 1, true, 0.8f), PLAYER_EPSILON);
		EXPECT_NEAR(0.8f, PlayerCalcFacing(0, 0, -1, -1, false, 10, 1, true, 0.8f), PLAYER_EPSILON);
		EXPECT_NEAR(0.8f, PlayerCalcFacing(0, 0, 0, -1, false, 10, 1, true, 0.8f), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, PlayerCalcFacing(0.8f, 0, 1, -1, false, 10, 1, false, 0.8f), PLAYER_EPSILON);
	}

	TEST(PlayerCalcTest, Facing_ArmOverridesTargetThenReturnsToTarget)
	{
		const float yaw = PlayerCalcFacing(0, 1, 0, -0.7f, true, 0.1f, PLAYER_DT, true, 1);
		EXPECT_NEAR(-0.7f, yaw, PLAYER_EPSILON);
		EXPECT_NEAR(1.0f, PlayerCalcFacing(yaw, 1, 0, -0.7f, false, 10, 1, true, 1), PLAYER_EPSILON);
	}

	// フリーカメラの攻撃の向き：スティックを倒していれば画面から見たその向き、倒していなければ体の向き
	TEST(PlayerCalcTest, FreeAimYaw_UsesStickElseBodyYaw)
	{
		const float pi = 3.14159265f;
		EXPECT_NEAR(0.3f + pi * 0.5f, PlayerCalcFreeAimYaw(-1.0f, 1.0f, 0.0f, 0.3f), PLAYER_EPSILON);
		EXPECT_NEAR(0.3f, PlayerCalcFreeAimYaw(-1.0f, 0.0f, 0.5f, 0.3f), PLAYER_EPSILON);
		EXPECT_NEAR(-1.0f, PlayerCalcFreeAimYaw(-1.0f, 0.0f, 0.0f, 0.3f), PLAYER_EPSILON);
	}

	// フリーカメラ：使い始めは攻撃の向きへ即座に向き、使っている間は回らず、終わると歩く向きへ戻る
	TEST(PlayerCalcTest, FreeLookFacing_SnapsOnStartThenHoldsWhileArmActive)
	{
		float yaw = PlayerCalcFreeLookFacing(0.0f, 1.0f, 0.0f, -0.9f, true, true, 0.1f, PLAYER_DT);
		EXPECT_NEAR(-0.9f, yaw, PLAYER_EPSILON);
		yaw = PlayerCalcFreeLookFacing(yaw, 1.0f, 0.0f, 0.5f, true, false, 10.0f, 1.0f);
		EXPECT_NEAR(-0.9f, yaw, PLAYER_EPSILON);
		EXPECT_NEAR(-0.9f + 0.1f, PlayerCalcFreeLookFacing(yaw, 1.0f, 0.0f, 0.5f, false, false, 0.1f, 1.0f), PLAYER_EPSILON);
	}

	// 1秒歩くと、歩く速さの分だけ進む
	TEST(PlayerCalcTest, Step_WalksAtMoveSpeed)
	{
		PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
		for (int i = 0; i < 60; i++) {
			body.Step(0.0f, 1.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
		}
		EXPECT_NEAR(6.0f, body.GetZ(), 1.0e-3f);
		EXPECT_NEAR(0.0f, body.GetX(), PLAYER_EPSILON);
		EXPECT_TRUE(body.GetOnGround());
	}

	// 斜め（長さが 1 を超える向き）でも速くならない
	TEST(PlayerCalcTest, Step_DiagonalIsNotFaster)
	{
		PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
		body.Step(1.0f, 1.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
		const float speed = sqrtf(body.GetVelocityX() * body.GetVelocityX() + body.GetVelocityZ() * body.GetVelocityZ());
		EXPECT_NEAR(6.0f, speed, PLAYER_EPSILON);
	}

	// 逆方向に移動入力を入れても突進の速度で進み、体の円がふちを越えたら落ちる。
	TEST(PlayerCalcTest, Step_RushOverridesWalkingAndFallsOffEdge)
	{
		PlayerBodyCalc body = MakeStandingBody(14.95f, 0.0f);
		const STAGE stage = MakePlayerStage();
		const PLAYER_PARAMS params = MakeParams();
		const VEC3 rush{ 14.0f, 0.0f, 0.0f };
		body.Step(-1.0f, 0.0f, false, PLAYER_DT, params, stage, rush);
		EXPECT_NEAR(14.0f, body.GetVelocityX(), PLAYER_EPSILON);
		EXPECT_NEAR(14.95f + 14.0f * PLAYER_DT, body.GetX(), PLAYER_EPSILON);

		for (int i = 0; i < 3; ++i) body.Step(-1.0f, 0.0f, false, PLAYER_DT, params, stage, rush);
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_LT(body.GetY(), stage.TopY);
	}

	// 空中で突進していても、浮島の上面に着地する。
	TEST(PlayerCalcTest, Step_RushLandsOnPlatform)
	{
		PlayerBodyCalc body{};
		body.SetPosition({ 0.0f, 0.1f, 0.0f });
		body.SetVelocity({ 0.0f, -9.0f, 0.0f });
		const STAGE stage = MakePlayerStage();
		body.Step(0.0f, 0.0f, false, PLAYER_DT, MakeParams(), stage, { 0.0f, 0.0f, 4.0f });
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(stage.TopY, body.GetY(), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, body.GetVelocityY(), PLAYER_EPSILON);
		EXPECT_NEAR(4.0f * PLAYER_DT, body.GetZ(), PLAYER_EPSILON);
	}

	// 高台は下から通り抜け、折り返して上から落ちてきたら着地する。
	TEST(PlayerCalcTest, Step_PassesUpThroughHighPlatformAndLandsOnIt)
	{
		const STAGE stage = MakePlayerStageWithHighPlatform();
		const PLAYER_PARAMS params = MakeParams();
		PlayerBodyCalc body{};
		body.SetPosition({ -8.0f, 3.5f, 8.0f });
		body.SetVelocity({ 0.0f, 12.0f, 0.0f });
		for (int i = 0; i < 4; ++i) {
			body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		}
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_GT(body.GetY(), stage.Platforms[0].TopY);

		for (int i = 0; i < 120 && !body.GetOnGround(); ++i) {
			body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		}
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(stage.Platforms[0].TopY, body.GetY(), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, body.GetVelocityY(), PLAYER_EPSILON);
	}

	// 高台のふちを歩いて出ると、同じ高さに留まらず下の浮島に着地する。
	TEST(PlayerCalcTest, Step_WalksOffHighPlatformOntoMainIsland)
	{
		const STAGE stage = MakePlayerStageWithHighPlatform();
		const PLAYER_PARAMS params = MakeParams();
		PlayerBodyCalc body{};
		body.SetPosition({ -5.05f, stage.Platforms[0].TopY, 8.0f });
		body.SetOnGround(true);
		for (int i = 0; i < 30 && body.GetOnGround(); ++i) {
			body.Step(1.0f, 0.0f, false, PLAYER_DT, params, stage);
		}
		EXPECT_FALSE(body.GetOnGround());

		for (int i = 0; i < 120 && !body.GetOnGround(); ++i) {
			body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		}
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(stage.TopY, body.GetY(), PLAYER_EPSILON);
	}

	// 立っているときにジャンプを押すと、上に飛ぶ
	TEST(PlayerCalcTest, Step_JumpWhenOnGround)
	{
		PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
		body.Step(0.0f, 0.0f, true, PLAYER_DT, MakeParams(), MakePlayerStage());
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_TRUE(body.GetY() > 0.0f);
		EXPECT_TRUE(body.GetVelocityY() > 0.0f);
	}

	// 空中ではジャンプできない（二段ジャンプしない）
	TEST(PlayerCalcTest, Step_NoJumpInAir)
	{
		PlayerBodyCalc body{};
		body.SetPosition({ body.GetX(), 3.0f, body.GetZ() });
		body.SetVelocity({ body.GetVelocityX(), -1.0f, body.GetVelocityZ() });
		body.Step(0.0f, 0.0f, true, PLAYER_DT, MakeParams(), MakePlayerStage());
		EXPECT_TRUE(body.GetVelocityY() < -1.0f);	// 重力でさらに下向きに
	}

	// ジャンプすると、そのうち浮島の上に着地して止まる
	TEST(PlayerCalcTest, Step_JumpAndLand)
	{
		PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
		body.Step(0.0f, 0.0f, true, PLAYER_DT, MakeParams(), MakePlayerStage());
		float highest = body.GetY();
		int frames = 1;
		while (!body.GetOnGround() && frames < 600) {
			body.Step(0.0f, 0.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
			if (body.GetY() > highest) highest = body.GetY();
			frames++;
		}
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(0.0f, body.GetY(), PLAYER_EPSILON);
		EXPECT_NEAR(0.0f, body.GetVelocityY(), PLAYER_EPSILON);
		// 一番高いところは、速さ 9・重力 25 なら 9² / (2 × 25) = 1.62 くらい
		EXPECT_TRUE(highest > 1.4f && highest < 1.8f);
	}

	// 浮島の端から歩き出ると、止まらずに落ちていく
	TEST(PlayerCalcTest, Step_WalkOffEdgeAndFall)
	{
		PlayerBodyCalc body = MakeStandingBody(14.95f, 0.0f);
		for (int i = 0; i < 60; i++) {
			body.Step(1.0f, 0.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
		}
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_TRUE(body.GetY() < -1.0f);
		EXPECT_TRUE(body.GetX() > 15.0f);
	}

	// 浮島の外の上から落ちてきても、着地しない（下の線まで落ちていく）
	TEST(PlayerCalcTest, Step_FallOutsidePlatformDoesNotLand)
	{
		PlayerBodyCalc body{};
		body.SetPosition({ 20.0f, body.GetY(), body.GetZ() });
		body.SetPosition({ body.GetX(), 1.0f, body.GetZ() });
		for (int i = 0; i < 120; i++) {
			body.Step(0.0f, 0.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
		}
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_TRUE(StageCalcIsOut(MakePlayerStage(), body.GetY()));
	}

	// 浮島より下から上がってきても、上の面に引っかからない
	TEST(PlayerCalcTest, Step_RisingFromBelowDoesNotLand)
	{
		PlayerBodyCalc body{};
		body.SetPosition({ body.GetX(), -0.5f, body.GetZ() });
		body.SetVelocity({ body.GetVelocityX(), 20.0f, body.GetVelocityZ() });
		body.Step(0.0f, 0.0f, false, PLAYER_DT, MakeParams(), MakePlayerStage());
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_TRUE(body.GetY() > -0.5f);
	}

	// 長く落ちても、落ちる速さは上限を超えない。ふつうのジャンプの高さは上限があっても変わらない
	TEST(PlayerCalcTest, Step_FallSpeedStopsAtLimit)
	{
		PLAYER_PARAMS params = MakeParams();
		params.MaxFallSpeed = 12.0f;
		PlayerBodyCalc falling{};
		falling.SetPosition({ 100.0f, 50.0f, 0.0f }); // 浮島の外
		for (int i = 0; i < 120; i++) falling.Step(0.0f, 0.0f, false, PLAYER_DT, params, MakePlayerStage());
		EXPECT_NEAR(-12.0f, falling.GetVelocityY(), PLAYER_EPSILON);

		float peaks[2] = {};
		for (int limited = 0; limited < 2; ++limited) {
			PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
			const PLAYER_PARAMS jumpParams = limited ? params : MakeParams();
			body.Step(0.0f, 0.0f, true, PLAYER_DT, jumpParams, MakePlayerStage());
			for (int i = 0; i < 120 && !body.GetOnGround(); i++) {
				if (body.GetY() > peaks[limited]) peaks[limited] = body.GetY();
				body.Step(0.0f, 0.0f, false, PLAYER_DT, jumpParams, MakePlayerStage());
			}
			EXPECT_TRUE(body.GetOnGround());
		}
		EXPECT_NEAR(peaks[0], peaks[1], PLAYER_EPSILON);
	}

	// 空中で1回だけジャンプでき、2回目は出せない。着地すると戻る
	TEST(PlayerCalcTest, Step_AirJumpOnceUntilLanding)
	{
		PLAYER_PARAMS params = MakeParams();
		params.AirJumps = 1;
		const STAGE stage = MakePlayerStage();
		PlayerBodyCalc body = MakeStandingBody(0.0f, 0.0f);
		body.Step(0.0f, 0.0f, true, PLAYER_DT, params, stage);
		for (int i = 0; i < 30; i++) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_TRUE(body.GetVelocityY() < 0.0f); // 落ち始めている
		body.Step(0.0f, 0.0f, true, PLAYER_DT, params, stage);
		EXPECT_TRUE(body.GetVelocityY() > 8.0f); // 空中ジャンプで上向きに戻る
		for (int i = 0; i < 30; i++) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		const float falling = body.GetVelocityY();
		body.Step(0.0f, 0.0f, true, PLAYER_DT, params, stage);
		EXPECT_TRUE(body.GetVelocityY() < falling); // 2回目は出ず、落ち続ける
		for (int i = 0; i < 240 && !body.GetOnGround(); i++) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_EQ(0, body.GetAirJumpsUsed());
	}
}

namespace Proto1Tests
{
	// 足場のふち（内の円は外れ、外の円だけが乗っている）では 0.3 秒立ったままで、過ぎたら体の円が外れるまで押し出されて落ちる。
	TEST(PlayerCalcTest, Step_CoyoteTimeThenPushedOffEdge)
	{
		const STAGE stage = MakePlayerStage();
		const PLAYER_PARAMS params = MakeParams();
		PlayerBodyCalc body = MakeStandingBody(15.4f, 0.0f);
		for (int i = 0; i < 15; ++i) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(15.4f, body.GetX(), PLAYER_EPSILON);

		for (int i = 0; i < 10; ++i) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_FALSE(body.GetOnGround());
		EXPECT_GT(body.GetX(), 15.0f + STAGE_BODY_RADIUS);
	}

	// 足場のふちに立っている間は、地上のジャンプができる（空中ジャンプの回数は使わない）。
	TEST(PlayerCalcTest, Step_JumpDuringCoyoteTime)
	{
		PlayerBodyCalc body = MakeStandingBody(15.4f, 0.0f);
		const PLAYER_PARAMS params = MakeParams();
		body.Step(0.0f, 0.0f, true, PLAYER_DT, params, MakePlayerStage());
		EXPECT_GT(body.GetVelocityY(), 0.0f);
		EXPECT_EQ(0, body.GetAirJumpsUsed());
	}

	// 報告された不具合：高い地形のふちから歩いて落ちたあと、壁の方へ歩いても地形の上へ移らない（壁で止まる）。
	TEST(PlayerCalcTest, Step_FallingOffTerrainEdgeDoesNotWarpOntoTop)
	{
		const STAGE stage = MakeTerrainStage();
		const PLAYER_PARAMS params = MakeParams();
		PlayerBodyCalc body{};
		body.SetPosition({ -0.2f, 3.0f, 0.0f });
		body.SetOnGround(true);
		for (int i = 0; i < 60 && body.GetOnGround(); ++i) body.Step(1.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_FALSE(body.GetOnGround());
		// 上の面より少し下まで落ちてから、壁の方へ歩く（ここで壁の中へ入って上へ移っていた）。
		for (int i = 0; i < 15; ++i) body.Step(0.0f, 0.0f, false, PLAYER_DT, params, stage);
		EXPECT_LT(body.GetY(), 2.5f);

		for (int i = 0; i < 120; ++i) {
			body.Step(-1.0f, 0.0f, false, PLAYER_DT, params, stage);
			EXPECT_LT(body.GetY(), 2.9f);
		}
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(0.0f, body.GetY(), PLAYER_EPSILON);
		EXPECT_GE(body.GetX(), STAGE_BODY_RADIUS * 0.9f);
	}

	// 体の幅より狭いすき間の上では、押し出せないので落ちずに立っている。
	TEST(PlayerCalcTest, Step_StandsOverGapNarrowerThanBody)
	{
		const STAGE stage = MakeTerrainStage(0.8f);
		PlayerBodyCalc body{};
		body.SetPosition({ 0.4f, 3.0f, 0.0f });
		body.SetOnGround(true);
		for (int i = 0; i < 60; ++i) body.Step(0.0f, 0.0f, false, PLAYER_DT, MakeParams(), stage);
		EXPECT_TRUE(body.GetOnGround());
		EXPECT_NEAR(3.0f, body.GetY(), PLAYER_EPSILON);
	}
}

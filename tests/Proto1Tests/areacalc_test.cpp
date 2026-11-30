#include <gtest/gtest.h>
#include "physics/areacalc.h"
#include <math.h>

namespace Proto1Tests
{
	static constexpr float AREA_EPSILON = 0.0001f;

	// 足元が (x, 0, z) の高さ 1.8・半径 0.5 の体。
	static CAPSULE AreaBody(float x, float z)
	{
		return { { x, 0.5f, z }, { x, 1.3f, z }, 0.5f };
	}

	// 正面の扇には入り、後ろ・横の外・遠く・上下の外には入らない。
	TEST(AreaCalcTest, InSector_FrontOnly)
	{
		const VEC3 origin{ 0.0f, 1.2f, 0.0f };
		const VEC3 forward{ 0.0f, 0.0f, 1.0f };
		const float half = 3.14159265f / 3.0f;
		EXPECT_TRUE(AreaCalcInSector(origin, forward, 0.0f, 2.0f, half, 1.0f, AreaBody(0.0f, 1.5f)));
		EXPECT_FALSE(AreaCalcInSector(origin, forward, 0.0f, 2.0f, half, 1.0f, AreaBody(0.0f, -1.5f)));
		EXPECT_FALSE(AreaCalcInSector(origin, forward, 0.0f, 2.0f, half, 1.0f, AreaBody(1.9f, 0.3f)));
		EXPECT_FALSE(AreaCalcInSector(origin, forward, 0.0f, 2.0f, half, 1.0f, AreaBody(0.0f, 4.0f)));
		const CAPSULE high{ { 0.0f, 5.0f, 1.5f }, { 0.0f, 5.8f, 1.5f }, 0.5f };
		EXPECT_FALSE(AreaCalcInSector(origin, forward, 0.0f, 2.0f, half, 1.0f, high));
	}

	// 相手の上側への斜め下の攻撃は、前へ少し進みながら下へ飛ばす。
	TEST(AreaCalcTest, MeteorLaunchesDownOnUpperContact)
	{
		const CAPSULE attacker{ { 0, 1.5f, 0 }, { 0, 2.3f, 0 }, 0.5f };
		const CAPSULE strike{ { 0, 2.2f, 0 }, { 0, 0.8f, 2.2f }, 0.4f };
		VEC3 direction{};
		ASSERT_TRUE(AreaCalcMeteorDirection(strike, attacker, AreaBody(0, 1.7f), direction));
		EXPECT_LT(direction.Y, -0.9f);
		EXPECT_GT(direction.Z, 0.0f);
		EXPECT_NEAR(1.0f, Vec3Length(direction), AREA_EPSILON);
	}

	// 横・下側からも通常の当たりは取れるが、メテオにはならない。
	TEST(AreaCalcTest, MeteorRejectsSideAndLowerContacts)
	{
		const CAPSULE target = AreaBody(0, 1.7f);
		const CAPSULE high{ { 0, 1.0f, 0 }, { 0, 1.8f, 0 }, 0.5f };
		const CAPSULE side{ { 0, 1.6f, 0 }, { 0, 1.6f, 2.2f }, 0.4f };
		const CAPSULE lower{ { 0, 0.9f, 0 }, { 0, 0.0f, 2.0f }, 0.4f };
		const CAPSULE down{ { 0, 2.2f, 0 }, { 0, 0.8f, 2.2f }, 0.4f };
		VEC3 direction{};
		ASSERT_TRUE(CollisionCapsuleCapsule(side, target).Hit);
		ASSERT_TRUE(CollisionCapsuleCapsule(lower, target).Hit);
		EXPECT_FALSE(AreaCalcMeteorDirection(side, high, target, direction));
		EXPECT_FALSE(AreaCalcMeteorDirection(lower, high, target, direction));
		EXPECT_FALSE(AreaCalcMeteorDirection(down, AreaBody(0, 0), target, direction));
		EXPECT_FALSE(AreaCalcMeteorDirection(down, high, AreaBody(2.0f, 1.7f), direction));
	}

	// 吹っ飛ばす向きは水平＋上で長さ 1、まわりへの向きは中心から外。
	TEST(AreaCalcTest, LaunchAndRadialDirections)
	{
		const VEC3 launch = AreaCalcLaunchDirection({ 0.0f, -3.0f, 2.0f }, 1.0f);
		EXPECT_NEAR(1.0f, Vec3Length(launch), AREA_EPSILON);
		EXPECT_NEAR(launch.Y, launch.Z, AREA_EPSILON);
		const VEC3 radial = AreaCalcRadialDirection({ 0.0f, 0.0f, 0.0f }, AreaBody(-2.0f, 0.0f), 0.0f, { 0.0f, 0.0f, 1.0f });
		EXPECT_NEAR(-1.0f, radial.X, AREA_EPSILON);
		const VEC3 turned = AreaCalcRotateYaw({ 0.0f, 0.0f, 1.0f }, 3.14159265f / 2.0f);
		EXPECT_NEAR(1.0f, turned.X, AREA_EPSILON);
	}

	// 線に並んだ相手のうち近い方が選ばれ、つかめない相手は飛ばす。
	TEST(AreaCalcTest, FirstOnRay_PicksNearestAvailable)
	{
		TENTACLE_TARGET targets[3] = {
			{ AreaBody(0.0f, 8.0f), true }, { AreaBody(0.0f, 4.0f), true }, { AreaBody(0.0f, 2.0f), false }
		};
		float distance = -1.0f;
		EXPECT_EQ(1, AreaCalcFirstOnRay({ 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 20.0f, 0.2f, targets, 3, &distance));
		EXPECT_NEAR(4.0f, distance, 0.01f);
		EXPECT_EQ(-1, AreaCalcFirstOnRay({ 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, 20.0f, 0.2f, targets, 3, nullptr));
	}

	// 扇に並べた線は、近い相手ほど多く当たる。
	TEST(AreaCalcTest, CountRays_MoreHitsWhenClose)
	{
		const VEC3 origin{ 0.0f, 1.0f, 0.0f };
		const VEC3 forward{ 0.0f, 0.0f, 1.0f };
		const float spread = 20.0f * 3.14159265f / 180.0f;
		const int near = AreaCalcCountRays(origin, forward, 7.5f, 0.18f, 7, spread, AreaBody(0.0f, 1.5f));
		const int far = AreaCalcCountRays(origin, forward, 7.5f, 0.18f, 7, spread, AreaBody(0.0f, 6.0f));
		EXPECT_EQ(7, near);
		EXPECT_TRUE(far >= 1 && far < near);
	}

	// 高台の上の相手は水平の扇には入らないが、相手へ上に傾けた扇には入る。水平に向ければ今までの扇と同じ。
	TEST(AreaCalcTest, InAimedSector_ReachesHighTarget)
	{
		const VEC3 origin{ 0.0f, 1.2f, 0.0f };
		const float half = 3.14159265f / 3.0f;
		const CAPSULE high{ { 0.0f, 2.8f, 1.5f }, { 0.0f, 3.6f, 1.5f }, 0.5f };
		EXPECT_FALSE(AreaCalcInSector(origin, { 0.0f, 0.0f, 1.0f }, 0.0f, 3.0f, half, 1.0f, high));
		EXPECT_TRUE(AreaCalcInAimedSector(origin, { 0.0f, 2.0f, 1.5f }, 0.0f, 3.0f, half, 1.0f, high));
		EXPECT_TRUE(AreaCalcInAimedSector(origin, { 0.0f, 0.0f, 1.0f }, 0.0f, 2.0f, half, 1.0f, AreaBody(0.0f, 1.5f)));
		EXPECT_FALSE(AreaCalcInAimedSector(origin, { 0.0f, 0.0f, 1.0f }, 0.0f, 2.0f, half, 1.0f, AreaBody(0.0f, -1.5f)));
	}
}

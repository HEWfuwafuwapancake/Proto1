// physics/capsulecalc.h（腕カプセル）の単体テスト
#include <gtest/gtest.h>
#include "physics/capsulecalc.h"
#include "physics/mapcalc.h"

static STAGE MakeCapsuleStage()
{
	STAGE stage{ 2.0f, -3.0f, 15.0f, 15.0f, 1.0f, 2.0f, -15.0f };
	stage.Platforms[0] = { 8.0f, -8.0f, 3.0f, 3.0f, 5.0f, 0.6f };
	stage.PlatformCount = 1;
	return stage;
}

static int CountActive(const ArmCapsuleCalc& calc)
{
	int count = 0;
	for (const auto& item : calc.GetItems()) if (item.Active) ++count;
	return count;
}

// 最初に8個置き、最初の7個だけで全種類がそろう。
TEST(ArmCapsuleCalcTest, StartsWithEightAndDrawsEveryTypeInFirstBag)
{
	ArmCapsuleCalc calc;
	calc.Start(MakeCapsuleStage(), 42u);
	EXPECT_EQ(CountActive(calc), 8);
	bool seen[ArmCapsuleCalc::TYPE_COUNT]{};
	for (int i = 0; i < ArmCapsuleCalc::TYPE_COUNT; ++i) {
		const auto& item = calc.GetItems()[i];
		ASSERT_TRUE(item.Active);
		ASSERT_GE(item.Type, 0);
		ASSERT_LT(item.Type, ArmCapsuleCalc::TYPE_COUNT);
		EXPECT_FALSE(seen[item.Type]);
		seen[item.Type] = true;
	}
}

// 60fps で90フレームごとに増え、16個を超えない。拾った枠は再利用できる。
TEST(ArmCapsuleCalcTest, SpawnsAtIntervalsUntilFull)
{
	const STAGE stage = MakeCapsuleStage();
	ArmCapsuleCalc calc;
	calc.Start(stage, 42u);
	constexpr float dt = 1.0f / 60.0f;
	for (int i = 0; i < 89; ++i) calc.Step(stage, dt);
	EXPECT_EQ(CountActive(calc), 8);
	calc.Step(stage, dt);
	EXPECT_EQ(CountActive(calc), 9);
	calc.Step(stage, 30.0f);
	EXPECT_EQ(CountActive(calc), 16);
	calc.Remove(0);
	EXPECT_EQ(CountActive(calc), 15);
	calc.Step(stage, 1.5f);
	EXPECT_EQ(CountActive(calc), 16);
}

// 出現の速さを2倍にすると、半分の45フレームごとに増える。
TEST(ArmCapsuleCalcTest, DoubleRateSpawnsAtHalfInterval)
{
	const STAGE stage = MakeCapsuleStage();
	ArmCapsuleCalc calc;
	calc.Start(stage, 42u);
	constexpr float dt = 1.0f / 60.0f;
	for (int i = 0; i < 44; ++i) calc.Step(stage, dt, 2.0f);
	EXPECT_EQ(CountActive(calc), 8);
	calc.Step(stage, dt, 2.0f);
	EXPECT_EQ(CountActive(calc), 9);
}

// 出現する点はすべて浮島か高台の上面にある。
TEST(ArmCapsuleCalcTest, PlacesCapsulesOnIslandAndPlatforms)
{
	const STAGE stage = MakeCapsuleStage();
	ArmCapsuleCalc calc;
	calc.Start(stage, 42u);
	calc.Step(stage, 12.0f);
	bool onIsland = false;
	bool onPlatform = false;
	for (const auto& item : calc.GetItems()) {
		ASSERT_TRUE(item.Active);
		const VEC3& p = item.Position;
		EXPECT_TRUE(StageCalcHasSupport(stage, p.X, p.Y, p.Z));
		onIsland = onIsland || p.Y == stage.TopY;
		onPlatform = onPlatform || p.Y == stage.Platforms[0].TopY;
	}
	EXPECT_TRUE(onIsland);
	EXPECT_TRUE(onPlatform);
}

// 触れている体で枠を探せる。取得して空いた枠はもう拾えない。
TEST(ArmCapsuleCalcTest, FindsTouchingBodyAndIgnoresRemovedItem)
{
	ArmCapsuleCalc calc;
	calc.Start(MakeCapsuleStage(), 42u);
	const VEC3 position = calc.GetItems()[0].Position;
	const CAPSULE body{ Vec3Add(position, { 0.0f, 0.5f, 0.0f }),
		Vec3Add(position, { 0.0f, 1.3f, 0.0f }), 0.5f };
	EXPECT_EQ(calc.FindTouching(body), 0);
	calc.Remove(0);
	EXPECT_NE(calc.FindTouching(body), 0);
}

// 対戦マップでは、決まった地点ではなく、坂でない床のいろいろな所（低い荷道・高い橋・岸など）に置く。穴の上には置かない。
TEST(ArmCapsuleCalcTest, TerrainMap_PlacesOnFlatFloorsAcrossTheMap)
{
	STAGE stage{};
	ASSERT_TRUE(MapCalcBuild(STAGE_MAP_MARKET, 1.0f, stage));
	ArmCapsuleCalc calc;
	calc.SetAmount(ArmCapsuleCalc::CAPACITY, 1.0);
	calc.Start(stage, 7u);
	int west = 0, east = 0;
	for (const ARM_CAPSULE_ITEM& item : calc.GetItems()) {
		ASSERT_TRUE(item.Active);
		float height = 0.0f;
		ASSERT_TRUE(StageCalcGroundHeight(stage, item.Position.X, item.Position.Z, height));
		EXPECT_NEAR(height, item.Position.Y, 0.001f);
		if (item.Position.X < 0.0f) ++west; else ++east;
	}
	// 両岸に散らばる。
	EXPECT_GT(west, 2);
	EXPECT_GT(east, 2);
}

// 乗った人を動かす床（郵便局のダッシュ板・ネオンビル群のジャンプ台）の上と、ふちから 1.25m 以内には置かない。
TEST(ArmCapsuleCalcTest, TerrainMap_AvoidsBeltsAndPads)
{
	constexpr float MARGIN = 1.25f;
	for (const STAGE_MAP map : { STAGE_MAP_POST_OFFICE, STAGE_MAP_NEON }) {
		STAGE stage{};
		ASSERT_TRUE(MapCalcBuild(map, 1.0f, stage));
		int movers = 0;
		for (uint32_t seed = 1; seed <= 200; ++seed) {
			ArmCapsuleCalc calc;
			calc.SetAmount(ArmCapsuleCalc::CAPACITY, 1.0);
			calc.Start(stage, seed);
			const auto expectOutside = [&](float minX, float maxX, float minZ, float maxZ) {
				++movers;
				for (const ARM_CAPSULE_ITEM& item : calc.GetItems()) {
					const VEC3& p = item.Position;
					EXPECT_FALSE(p.X > minX - MARGIN && p.X < maxX + MARGIN && p.Z > minZ - MARGIN && p.Z < maxZ + MARGIN)
						<< "map " << map << " seed " << seed << " (" << p.X << ", " << p.Z << ")";
				}
			};
			for (int i = 0; i < stage.BeltCount; ++i) {
				const STAGE_BELT& belt = stage.Belts[i];
				expectOutside(belt.MinX, belt.MaxX, belt.MinZ, belt.MaxZ);
			}
			for (int i = 0; i < stage.RegionCount; ++i) {
				const STAGE_REGION& region = stage.Regions[i];
				if (region.Surface == STAGE_SURFACE_PAD) expectOutside(region.MinX, region.MaxX, region.MinZ, region.MaxZ);
			}
		}
		EXPECT_EQ(movers, 400); // どちらのマップにも、動かす床が2つある
	}
}

// 長い腕も短い腕も両端がドームの内側にあり、回転しても中心がずれない。
TEST(CapsulePoseTest, CentersAndFits)
{
	for (float r : { 0.52f, 0.72f }) {
		for (float length : { 0.7f, 1.5f, 3.2f }) {
			for (float t : { 0.0f, 0.8f, 3.0f }) {
				const auto pose = CapsulePose::Make(r, t, length);
				const VEC3 end = Vec3Add(pose.Shoulder, Vec3Scale(pose.Direction, length * pose.Scale));
				EXPECT_NEAR(pose.Shoulder.X + end.X, 0, 0.0001f);
				EXPECT_NEAR(pose.Shoulder.Z + end.Z, 0, 0.0001f);
				EXPECT_NEAR(pose.Shoulder.Y + end.Y, r * 0.9f, 0.0001f);
				for (VEC3 point : { pose.Shoulder, end }) {
					EXPECT_GT(point.Y, 0);
					EXPECT_LT(Vec3Dot(point, point), r * r);
				}
			}
		}
	}
}

TEST(CapsulePoseTest, QuarterTurn)
{
	const auto a = CapsulePose::Make(1, 0, 1);
	const auto b = CapsulePose::Make(1, 1.5707963f / 1.7f, 1);
	EXPECT_NEAR(a.Direction.X, 0.96f, 0.0001f);
	EXPECT_NEAR(b.Direction.Z, a.Direction.X, 0.0001f);
	EXPECT_NEAR(b.Direction.X, 0, 0.0001f);
	EXPECT_NEAR(Vec3Dot(b.Direction, b.Direction), 1, 0.0001f);
}

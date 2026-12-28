#include "game/stage.h"
#include "core/dx11.h"
#include "core/gametime.h"
#include "core/shader.h"
#include "render/model.h"
#include "render/shape.h"
#include "render/texture.h"
#include <math.h>
#include <cstdint>
#include <vector>


//------------------------------------------------------------------------------
//	調整用の値
//------------------------------------------------------------------------------
static constexpr float STAGE_WIDTH = 30.0f;		// 浮島の横幅（X）
static constexpr float STAGE_DEPTH = 30.0f;		// 浮島の奥行き（Z）
static constexpr float STAGE_THICKNESS = 2.0f;	// 浮島の厚さ（見た目だけ）
static constexpr float STAGE_TOP_Y = 0.0f;		// 浮島の上の面の高さ
static constexpr XMFLOAT4 BOOK_COVERS[] = {
	{ 0.90f, 0.19f, 0.28f, 1 }, { 0.13f, 0.56f, 0.89f, 1 },
	{ 0.65f, 0.32f, 0.80f, 1 }, { 1.00f, 0.55f, 0.08f, 1 }
};
static constexpr XMFLOAT4 PAPER_COLOR{ 1.0f, 0.93f, 0.74f, 1 };
static constexpr XMFLOAT4 BRASS_COLOR{ 1.0f, 0.76f, 0.23f, 1 };
static constexpr float OUT_Y = -15.0f;			// 場外の下の線（これより下に落ちたら場外）
static constexpr float OUT_TOP_Y = 30.0f;		// 場外の天井の線（全マップ共通。ネオンのジャンプ台（約21）から跳んで槍で上がっても届かない高さ）
static constexpr XMFLOAT4 STAGE_COLOR = { 0.45f, 0.65f, 0.4f, 1.0f };	// 浮島の色（仮。くすんだ緑）
static constexpr STAGE_PLATFORM STAGE_PLATFORMS[] = {
	{ -8.0f,  8.0f, 3.0f, 3.0f, 4.0f, 0.6f },
	{  8.0f, -8.0f, 3.0f, 3.0f, 4.0f, 0.6f },
	{  8.0f,  8.0f, 3.0f, 3.0f, 6.5f, 0.6f },
	{ -8.0f, -8.0f, 3.0f, 3.0f, 6.5f, 0.6f },
};
static constexpr int STAGE_PLATFORM_COUNT = sizeof(STAGE_PLATFORMS) / sizeof(STAGE_PLATFORMS[0]);
static_assert(STAGE_PLATFORM_COUNT <= STAGE_PLATFORM_MAX, "Too many stage platforms");
// 対戦マップの色（メニューと同じピンク・黄緑・紫を軸にした、ポップな色。2026-11-24 に管理者の依頼で設計書の色から変えた）
// 郵便局の区画・ダッシュ板の帯は白で描き、色は子供部屋のテクスチャとシェーダー（shaders/toyRoom.hlsli）で付ける（No.268）
static constexpr XMFLOAT4 POST_EDGE_COLOR = { 1.00f, 0.80f, 0.15f, 1.0f };		// 外周の帯（黄色）
static constexpr XMFLOAT4 BELT_ARROW_COLOR = { 0.35f, 1.00f, 1.00f, 1.0f };		// ダッシュ板の山形（水色）
static constexpr XMFLOAT4 MARKET_SHORE_COLOR = { 1.00f, 0.86f, 0.45f, 1.0f };	// 岸（ひまわり色）
static constexpr XMFLOAT4 MARKET_RAMP_COLOR = { 1.00f, 0.66f, 0.35f, 1.0f };		// 坂（オレンジ）
static constexpr XMFLOAT4 MARKET_LOW_COLOR = { 0.25f, 0.82f, 0.76f, 1.0f };		// 低い荷道と搬入橋（ミント）
static constexpr XMFLOAT4 MARKET_SHUTTER_COLOR = { 1.00f, 0.42f, 0.30f, 1.0f };	// 南の橋（朱色）
static constexpr XMFLOAT4 MARKET_TRAM_COLOR = { 0.30f, 0.62f, 1.00f, 1.0f };		// 北の橋（市電の屋根。空色）
static constexpr XMFLOAT4 MARKET_TRAM_WINDOW_COLOR = { 0.20f, 0.12f, 0.40f, 1.0f };	// 市電の窓枠（濃い紫）
static constexpr XMFLOAT4 MARKET_BASE_COLOR = { 1.00f, 0.45f, 0.62f, 1.0f };		// 建物の基礎（ピンク）
static constexpr XMFLOAT4 MARKET_LINE_COLOR = { 1.00f, 1.00f, 1.00f, 1.0f };		// 地割れの縁の白線
static constexpr float BRIDGE_DRAW_THICKNESS = 0.5f;	// 片面の橋の板の厚さ（見た目だけ）
static constexpr float RAMP_SLAB_THICKNESS = 0.5f;		// 坂の上面の板の厚さ（見た目だけ）
static constexpr float DRAW_HEIGHT_EPSILON = 0.01f;	// 地形を描くときに高さをくらべる誤差（台帳の式の小数の誤差を吸収する。見た目だけ）
static constexpr float HOLE_FILL_THICKNESS = 0.5f;	// 床の穴に入る区画（荷道など）を、穴のいちばん低い所からさらに下へ描く厚さ（見た目だけ）
static constexpr float MARK_LIFT = 0.02f;				// 床に描く印を浮かせる高さ（床と重ならないように）
static constexpr float POST_EDGE_WIDTH = 0.20f;			// 郵便局の外周の帯の幅
static constexpr float MARKET_LINE_WIDTH = 0.15f;		// 市場の縁の白線の幅
static constexpr float MARKET_LINE_DASH = 1.2f;			// 欠けた白線の1本の長さ（同じだけ空ける）
static constexpr float SQRT2 = 1.41421356f;
// 空の色と、モデルで描くマップの景観（並びは STAGE_MAP と同じ。モデルは頂点の色にライトを焼き込んだ GLB）
static constexpr XMFLOAT4 DEFAULT_SKY_COLOR = { 0.4f, 0.6f, 0.9f, 1.0f };	// 郵便局・市場・浮島の空（今までの青）
// 景観の霧（届いた元のゲームのシェーダーと同じ。カメラから FOG_DISTANCE 離れると、霧の色へ FOG_AMOUNT だけ寄せる）
static constexpr float FOG_DISTANCE = 65.0f;
static constexpr float FOG_AMOUNT = 0.55f;
static constexpr float STATION_FOG_DISTANCE = 40.0f;	// 廃駅だけ霧を濃くする（元より近くで霧が一番濃くなり）
static constexpr float STATION_FOG_AMOUNT = 0.8f;		// （霧の色へ強く寄せる）
static constexpr float NEON_GAMMA = 0.55f;			// ネオンの景観は色を 0.55 乗で明るく持ち上げて焼き込んである
static constexpr float NEON_GLOW_STRENGTH = 0.13f;	// ネオンの中央（原点）のまわりに足す赤い光の強さ
static constexpr float NEON_GLOW_RADIUS = 10.0f;		// その光が弱まる距離
/// @brief マップごとの見た目（空の色・景観のモデル・霧）
struct MAP_LOOK
{
	XMFLOAT4 Sky;		// 空の色
	const char* Model;	// 景観のモデル（nullptr なら区画の箱で描き、霧は掛けない）
	FOG Fog;			// 景観に掛ける霧
};
static constexpr FOG NO_FOG = {};
static constexpr MAP_LOOK MAP_LOOKS[STAGE_MAP_COUNT] = {
	{ DEFAULT_SKY_COLOR, nullptr, NO_FOG },	// 郵便局
	{ { .35f, .28f, .22f, 1.0f }, "assets/models/maps/kitbench.glb", NO_FOG }, // 三本橋：模型の作業机
	{ { 0.30f, 0.13f, 0.43f, 1.0f }, "assets/models/maps/neon.glb",		// ネオンビル群（紫の夕空。中央が赤く光る）
		{ { 0.22f, 0.09f, 0.32f, FOG_AMOUNT }, FOG_DISTANCE, NEON_GAMMA, NEON_GLOW_STRENGTH, NEON_GLOW_RADIUS } },
	{ { 0.63f, 0.43f, 0.31f, 1.0f }, "assets/models/maps/coliseum.glb",	// コロシアム（砂岩の色の空と、赤茶の霧）
		{ { 0.57f, 0.41f, 0.30f, FOG_AMOUNT }, FOG_DISTANCE, 1.0f, 0.0f, 1.0f } },
	{ { 0.57f, 0.83f, 0.90f, 1.0f }, "assets/models/maps/station.glb",		// 廃駅（晴天の水色の空と、青緑の霧）
		{ { 0.54f, 0.71f, 0.69f, STATION_FOG_AMOUNT }, STATION_FOG_DISTANCE, 1.0f, 0.0f, 1.0f } },
	{ DEFAULT_SKY_COLOR, nullptr, NO_FOG },	// 浮島
};
static constexpr const char* COLUMN_MODEL = "assets/models/maps/coliseum_column.glb";	// 倒れる柱（根元が原点、+Y が柱の先）
static constexpr float COLUMN_DAMAGE_SHADE = 0.35f;	// 柱の耐久が尽きたときに暗くする割合（傷みを色で見せる）

// ---- 郵便局のまわりの子供部屋（No.268。チームの作例 StarMail_Maya 1 から。見た目だけで、当たり判定はない） ----
// XZ はマップの広さの倍率を掛け、高さ（Y）はそのまま使う。
static constexpr XMFLOAT4 TOY_WHITE = { 1.0f, 1.0f, 1.0f, 1.0f };	// 子供部屋はテクスチャ・頂点の色をそのまま出す
static constexpr const char* TOY_TEXTURE_PATHS[] = {	// 並びは Stage::TOY_TEXTURE
	"assets/textures/toyroom/wood.png",
	"assets/textures/toyroom/clouds.png",
	"assets/textures/toyroom/fabric.png",
	"assets/textures/toyroom/cardboard.png",
	"assets/textures/toyroom/belt.png",
	"assets/textures/toyroom/toy.png",
	"assets/textures/toyroom/window.png",
};
static constexpr const char* TOY_SET_MODEL = "assets/models/maps/toyroom/StarMail.glb";	// Maya のセット（ロボット・ロケット・色鉛筆など）
static constexpr float OCTAGON_TOP_LIFT = 0.003f;	// 八角形の床に重ねて貼る面を浮かせる高さ（区画の箱の上の面と重ならないように）
static constexpr float ROOM_HALF = 50.0f;			// 部屋の壁までの距離（中心から）
static constexpr float ROOM_WALL_CENTER_Y = 15.0f;	// 壁の中心の高さ
static constexpr float ROOM_WALL_HEIGHT = 44.0f;	// 壁の高さ
static constexpr float ROOM_WALL_THICKNESS = 0.3f;	// 壁の厚さ
static constexpr float ROOM_WALL_OVERLAP = 2.0f;	// X の向きの壁を、隅で重ねるために長くする長さ
static constexpr float ROOM_FLOOR_Y = -8.4f;		// 部屋の床（浮島の下に見える床）の中心の高さ
static constexpr float ROOM_CEILING_Y = 36.5f;		// 天井の中心の高さ
static constexpr float ROOM_SLAB_THICKNESS = 0.5f;	// 部屋の床・天井の厚さ
static constexpr float WINDOW_CENTER_Y = 17.0f;		// 窓（Z の向きの2つの壁）の中心の高さ
static constexpr float WINDOW_Z = 49.1f;			// 窓の Z（壁より少し内側）
static constexpr float WINDOW_WIDTH = 13.7f;		// 窓の幅
static constexpr float WINDOW_HEIGHT = 17.8f;		// 窓の高さ
static constexpr float WINDOW_THICKNESS = 0.2f;		// 窓の厚さ
/// @brief 子供部屋の家具1つ（Poly Haven・Mint の CC0 素材。出典は assets/models/maps/toyroom/README.md）
struct TOY_FURNITURE
{
	const char* Model;		// モデル
	XMFLOAT3 Position;		// 原点を置く場所（XZ は広さの倍率を掛ける）
	float Size;				// 大きさの倍率
	bool Turned;			// モデルの X と Z を入れかえて置くか（true：本棚・机・椅子のように壁ぎわへ向ける、false：そのまま）
	bool Flip;				// 入れかえたときに、モデルの Z（置いたあとの X）を逆向きにするか（true：机・椅子、false：本棚）
};
static constexpr TOY_FURNITURE TOY_FURNITURES[] = {
	{ "assets/models/maps/toyroom/vintage_day_bed/vintage_day_bed_1k.gltf",				{   0.0f, -8.0f, -36.0f }, 14.0f, false, false },	// ベッド
	{ "assets/models/maps/toyroom/throw_pillows_01/throw_pillows_01_1k.gltf",			{  -5.0f,  1.4f, -39.0f }, 11.0f, false, false },	// 枕
	{ "assets/models/maps/toyroom/wooden_bookshelf_worn/wooden_bookshelf_worn_1k.gltf",	{ -42.0f, -8.0f,   4.0f }, 13.0f, true,  false },	// 本棚
	{ "assets/models/maps/toyroom/SchoolDesk_01/SchoolDesk_01_1k.gltf",					{  39.0f, -8.0f,   6.0f }, 17.0f, true,  true  },	// 机
	{ "assets/models/maps/toyroom/WoodenChair_01/WoodenChair_01_1k.gltf",				{  32.0f, -8.0f,   9.0f },  6.5f, true,  true  },	// 椅子
	{ "assets/models/maps/toyroom/desk_lamp_arm_01/desk_lamp_arm_01_1k.gltf",			{  39.0f,  7.1f,   6.0f },  5.0f, false, false },	// ランプ（机の上）
	{ "assets/models/maps/toyroom/alarm_clock_01/alarm_clock_01_1k.gltf",				{  40.0f,  7.0f,   9.0f }, 16.0f, false, false },	// 時計（机の上）
	{ "assets/models/maps/toyroom/gamepad/gamepad_1k.gltf",								{  37.0f,  7.0f,   3.0f }, 10.0f, false, false },	// ゲームパッド（机の上）
	{ "assets/models/maps/toyroom/rubber_duck_toy/rubber_duck_toy_1k.gltf",				{  37.0f, -7.9f, -28.0f }, 28.0f, false, false },	// アヒル
	{ "assets/models/maps/toyroom/teddy.glb",											{ -36.0f,  3.0f,  36.0f }, 14.5f, false, false },	// テディベア
};


STAGE Stage::MakeIsland(void)
{
	STAGE stage{};
	stage.CenterX = 0.0f;
	stage.CenterZ = 0.0f;
	stage.HalfWidth = STAGE_WIDTH * 0.5f;
	stage.HalfDepth = STAGE_DEPTH * 0.5f;
	stage.TopY = STAGE_TOP_Y;
	stage.Thickness = STAGE_THICKNESS;
	stage.OutY = OUT_Y;
	stage.PlatformCount = STAGE_PLATFORM_COUNT;
	for (int i = 0; i < stage.PlatformCount; ++i) {
		stage.Platforms[i] = STAGE_PLATFORMS[i];
	}
	return stage;
}

void Stage::Reset(void)
{
	m_Stage = MakeIsland();
	m_Map = STAGE_MAP_ISLAND;
	m_Scale = 1.0f;
	m_Pillars.Setup(m_Stage);
	SetClearColor(MAP_LOOKS[m_Map].Sky);
}

void Stage::SetMap(STAGE_MAP map, float scale, float ringOutDistance)
{
	if (!MapCalcBuild(map, scale, m_Stage)) {
		SetSizeScale(scale);
		m_Stage.SideOutDistance = ringOutDistance;
		m_Stage.OutTopY = OUT_TOP_Y;
		return;
	}
	m_Stage.SideOutDistance = ringOutDistance;
	m_Stage.OutTopY = OUT_TOP_Y;
	m_Map = map;
	m_Scale = scale;
	// 作り直すたびに柱を全部立て直す（試合の始め・もう一度でも元に戻る）。空の色は次の画面を消すときから使う。
	m_Pillars.Setup(m_Stage);
	SetClearColor(MAP_LOOKS[m_Map].Sky);
}

#ifdef _DEBUG
void Stage::DebugSetFlatFloor(float halfSize)
{
	m_Stage.HalfWidth = halfSize;
	m_Stage.HalfDepth = halfSize;
	m_Stage.PlatformCount = 0;
	m_Pillars.Setup(m_Stage);
}
#endif

void Stage::HitPillar(int index, int source, int attacker, float damage, const VEC3& direction)
{
	m_Pillars.Hit(index, source, attacker, damage, direction);
}

int Stage::StepPillars(const CAPSULE (&bodies)[FIGHTER_COUNT], const bool (&hittable)[FIGHTER_COUNT], PILLAR_IMPACT impacts[], int maxImpacts)
{
	return m_Pillars.Step(GameTimeGetDeltaTime(), bodies, hittable, m_Stage, impacts, maxImpacts);
}

void Stage::SetSizeScale(float scale)
{
	Reset();
	m_Scale = scale;
	m_Stage.HalfWidth *= scale;
	m_Stage.HalfDepth *= scale;
	for (int i = 0; i < m_Stage.PlatformCount; ++i) {
		m_Stage.Platforms[i].CenterX *= scale;
		m_Stage.Platforms[i].CenterZ *= scale;
	}
}

ID3D11ShaderResourceView* Stage::GetGimmickTexture() const
{
	if (m_Map == STAGE_MAP_MARKET) return m_WorkshopRing;
	return m_Map == STAGE_MAP_POST_OFFICE ? m_ToyTextures[TOY_TEXTURE_DOTS] : nullptr;
}

void Stage::Finalize(void)
{
	SAFE_RELEASE(m_PracticeMat);
	SAFE_RELEASE(m_WorkshopRing);
	for (ID3D11ShaderResourceView*& texture : m_ToyTextures) SAFE_RELEASE(texture);
}

void Stage::Update(void)
{

}

void Stage::Draw(void) const
{
	if (m_MapModels[m_Map] >= 0) {
		DrawModelMap(m_MapModels[m_Map]);
		return;
	}
	if (m_Stage.HasTerrain) {
		DrawTerrain();
		return;
	}
	const auto drawPlatform = [](const STAGE_PLATFORM& platform) {
		// 上の面が TopY になるように、箱の中心を厚さの半分だけ下げる
		const XMFLOAT3 center = { platform.CenterX, platform.TopY - platform.Thickness * 0.5f, platform.CenterZ };
		const XMFLOAT3 size = { platform.HalfWidth * 2.0f, platform.Thickness, platform.HalfDepth * 2.0f };
		ShapeDrawBox(center, size, STAGE_COLOR);
	};
	drawPlatform({ m_Stage.CenterX, m_Stage.CenterZ, m_Stage.HalfWidth, m_Stage.HalfDepth,
		m_Stage.TopY, m_Stage.Thickness });
	for (int i = 0; i < m_Stage.PlatformCount; ++i) {
		drawPlatform(m_Stage.Platforms[i]);
	}
}

// 工作マットの方眼、定規の目盛り、破線を1枚にまとめる。
// 遠くの細い線はテクスチャのミップマップでなめらかにする。
ID3D11ShaderResourceView* Stage::CreatePracticeMat()
{
	static constexpr int SIDE = 896;
	static constexpr int UNIT = 32;
	std::vector<uint32_t> pixels(SIDE * SIDE);
	for (int row = 0; row < SIDE; ++row) {
		const int z = (row < SIDE / 2) ? row : SIDE - row - 1;
		for (int column = 0; column < SIDE; ++column) {
			const int x = (column < SIDE / 2) ? column : SIDE - column - 1;
			const int edge = x < z ? x : z;
			const int along = x < z ? z : x;
			uint32_t ink = 0xff308d89;
			if (x % UNIT == 0 || z % UNIT == 0) ink = 0xff54a39c;
			if (x % (UNIT * 4) == 0 || z % (UNIT * 4) == 0) ink = 0xff72b2a5;
			if (edge < UNIT) {
				ink = 0xff1f696e;
				const int tick = along % UNIT < 2 ? 16 : 8;
				if (edge < 3 || edge > UNIT - 3 || (along % 8 < 2 && edge >= UNIT - tick))
					ink = 0xfff6dd96;
			}
			else if (edge >= 42 && edge < 45 && along % 23 < 14) ink = 0xffb5d9bb;
			pixels[row * SIDE + column] = ink;
		}
	}
	return TextureCreateBGRA(pixels.data(), SIDE, SIDE);
}

void Stage::DrawTutorial() const
{
	const float x = m_Stage.HalfWidth, z = m_Stage.HalfDepth;
	const float y = m_Stage.TopY;
	const float thickness = m_Stage.Thickness;
	// 窓から入る日差しと、郵便局の背景にあるロボット・色鉛筆・本棚を共有する。
	Shader_SetLightEnable(false);
	Shader_SetToyRoom(m_Scale, SHADER_TOY_MODE_OTHER);
	ShapeSetTexture(m_ToyTextures[TOY_TEXTURE_WOOD]);
	ShapeDrawBox({ 0, y - thickness * 0.5f, 0 }, { x * 2, thickness, z * 2 }, TOY_WHITE);
	ShapeSetTexture(m_PracticeMat);
	ShapeDrawOctagonTop(x - 0.8f, z - 0.8f, 0.42f, y + OCTAGON_TOP_LIFT,
		m_PracticeMat ? TOY_WHITE : XMFLOAT4{ 0.19f, 0.55f, 0.54f, 1 });
	ShapeSetTexture(nullptr);

	// 最初のカプセルへ向かう山形のテープと、ダミーの位置を示す短い線。
	for (int side = -1; side <= 1; side += 2) {
		for (int k = 0; k < 2; ++k) {
			const float tip = -3.45f - k * 0.69f;
			ShapeDrawBoxAlong({ 0, y + MARK_LIFT, tip }, { side * 0.64f, y + MARK_LIFT, tip - 0.35f },
				0.16f, MARK_LIFT, BRASS_COLOR);
		}
		for (int k = -1; k <= 1; ++k) {
			ShapeDrawBox({ k * 3.0f, y + MARK_LIFT, 7 + side * 0.8f }, { 1.7f, MARK_LIFT, 0.09f }, PAPER_COLOR);
		}
	}

	// 空中の足場は色違いの絵本。表紙の上を実際の着地面に揃える。
	for (int i = 0; i < m_Stage.PlatformCount; ++i) {
		const auto& p = m_Stage.Platforms[i];
		const auto& cover = BOOK_COVERS[i % 4];
		const float w = p.HalfWidth * 2, d = p.HalfDepth * 2;
		const float middle = p.TopY - p.Thickness * 0.5f;
		const float spine = p.CenterX + (p.CenterX < 0 ? -1 : 1) * (p.HalfWidth - 0.22f);
		ShapeDrawBox({ p.CenterX, middle, p.CenterZ }, { w - 0.18f, p.Thickness - 0.18f, d - 0.18f }, PAPER_COLOR);
		for (int side = -1; side <= 1; side += 2) {
			const float coverY = middle + side * (p.Thickness - 0.1f) * 0.5f;
			ShapeDrawBox({ p.CenterX, coverY, p.CenterZ }, { w, 0.1f, d }, cover);
		}
		ShapeDrawBox({ spine, middle, p.CenterZ }, { 0.44f, p.Thickness, d + 0.02f }, cover);
		for (int side = -1; side <= 1; side += 2)
			ShapeDrawBox({ spine, middle, p.CenterZ + side * (p.HalfDepth - 0.78f) }, { 0.47f, p.Thickness + 0.03f, 0.23f }, BRASS_COLOR);
	}
	DrawToyRoom(); // ライト・霧・テクスチャを元に戻す
}

const STAGE& Stage::GetStage(void) const
{
	return m_Stage;
}

void Stage::Initialize(void)
{
	m_PracticeMat = CreatePracticeMat();
	// 景観のモデルは起動時に1回だけ読む（マップを選び直しても読み直さない）。
	for (int i = 0; i < STAGE_MAP_COUNT; ++i) m_MapModels[i] = MAP_LOOKS[i].Model ? ModelLoad(MAP_LOOKS[i].Model) : -1;
	m_ColumnModel = ModelLoad(COLUMN_MODEL);
	m_WorkshopRing = TextureLoadFromFile("assets/textures/workshop/lift.png");
	// 郵便局のまわりの子供部屋も、起動時に1回だけ読む。
	static_assert(sizeof(TOY_TEXTURE_PATHS) / sizeof(TOY_TEXTURE_PATHS[0]) == TOY_TEXTURE_COUNT, "TOY_TEXTURE_PATHS must match Stage::TOY_TEXTURE");
	static_assert(sizeof(TOY_FURNITURES) / sizeof(TOY_FURNITURES[0]) == TOY_FURNITURE_MAX, "TOY_FURNITURES must match Stage::TOY_FURNITURE_MAX");
	for (int i = 0; i < TOY_TEXTURE_COUNT; ++i) m_ToyTextures[i] = TextureLoadFromFile(TOY_TEXTURE_PATHS[i]);
	m_ToySetModel = ModelLoad(TOY_SET_MODEL);
	for (int i = 0; i < TOY_FURNITURE_MAX; ++i) m_ToyFurnitureModels[i] = ModelLoad(TOY_FURNITURES[i].Model);
	Reset();
}

void Stage::DrawModelMap(int model) const
{
	// 景観は頂点の色にライトを焼き込んであるので、ライトを切って描く。マップの広さの倍率は XZ だけに掛ける（高さはそのまま）。
	// 元のゲームは面の向きをそろえずに裏の面も描いていたので、カリングも切る。遠くは霧の色へ寄せる。
	static constexpr XMFLOAT4 WHITE = { 1.0f, 1.0f, 1.0f, 1.0f };
	const float s = m_Scale;
	Shader_SetLightEnable(false);
	Shader_SetFog(MAP_LOOKS[m_Map].Fog);
	SetCullEnable(false);
	ModelDraw(model, { 0.0f, 0.0f, 0.0f }, { s, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, s }, WHITE);
	for (int i = 0; i < m_Pillars.GetCount(); ++i) {
		// 柱は根元を中心に、倒れる向きへ傾ける（太さだけ広さの倍率にする）。傷むほど暗くする。
		const PILLAR_POSE pose = m_Pillars.GetPose(i);
		const float shade = 1.0f - pose.Damage * COLUMN_DAMAGE_SHADE;
		ModelDraw(m_ColumnModel, { pose.Base.X, pose.Base.Y, pose.Base.Z },
			{ pose.Side.X * s, pose.Side.Y * s, pose.Side.Z * s }, { pose.Axis.X, pose.Axis.Y, pose.Axis.Z },
			{ pose.Front.X * s, pose.Front.Y * s, pose.Front.Z * s }, { shade, shade, shade, 1.0f });
	}
	SetCullEnable(true);
	Shader_SetFog(NO_FOG);
	Shader_SetLightEnable(true);
}

void Stage::DrawTerrain(void) const
{
	if (m_Map != STAGE_MAP_POST_OFFICE) {
		for (int i = 0; i < m_Stage.RegionCount; ++i) DrawRegion(m_Stage.Regions[i]);
		DrawMarks();
		return;
	}
	// 郵便局：区画ごとに子供部屋のテクスチャを貼り、部屋の光で描く（光はシェーダーで付けるので、ふつうのライトは切る）。
	Shader_SetLightEnable(false);
	for (int i = 0; i < m_Stage.RegionCount; ++i) {
		const STAGE_REGION& region = m_Stage.Regions[i];
		SHADER_TOY_MODE mode = SHADER_TOY_MODE_OTHER;
		TOY_TEXTURE texture = TOY_TEXTURE_BELT;
		switch (region.Surface) {
		case STAGE_SURFACE_FLOOR: mode = SHADER_TOY_MODE_FLOOR; texture = TOY_TEXTURE_WOOD; break;
		case STAGE_SURFACE_CENTER: mode = SHADER_TOY_MODE_CENTER; texture = TOY_TEXTURE_FABRIC; break;
		case STAGE_SURFACE_ROOF: mode = SHADER_TOY_MODE_ROOF; texture = TOY_TEXTURE_CARD; break;
		default: break;
		}
		Shader_SetToyRoom(m_Scale, mode);
		ShapeSetTexture(m_ToyTextures[texture]);
		DrawRegion(region);
	}
	ShapeSetTexture(nullptr);
	Shader_SetFog(NO_FOG);
	Shader_SetLightEnable(true);
	DrawMarks();
	DrawToyRoom();
}

void Stage::DrawToyRoom(void) const
{
	const float s = m_Scale;
	Shader_SetLightEnable(false);
	// 壁（雲の壁紙）・部屋の床・天井。
	Shader_SetToyRoom(s, SHADER_TOY_MODE_WALL);
	ShapeSetTexture(m_ToyTextures[TOY_TEXTURE_WALL]);
	const float wallLong = (ROOM_HALF * 2.0f + ROOM_WALL_OVERLAP) * s;
	for (int side = -1; side <= 1; side += 2) {
		ShapeDrawBox({ 0.0f, ROOM_WALL_CENTER_Y, side * ROOM_HALF * s }, { wallLong, ROOM_WALL_HEIGHT, ROOM_WALL_THICKNESS }, TOY_WHITE);
		ShapeDrawBox({ side * ROOM_HALF * s, ROOM_WALL_CENTER_Y, 0.0f }, { ROOM_WALL_THICKNESS, ROOM_WALL_HEIGHT, ROOM_HALF * 2.0f * s }, TOY_WHITE);
	}
	const XMFLOAT3 slab = { ROOM_HALF * 2.0f * s, ROOM_SLAB_THICKNESS, ROOM_HALF * 2.0f * s };
	ShapeSetTexture(m_ToyTextures[TOY_TEXTURE_WOOD]);
	ShapeDrawBox({ 0.0f, ROOM_FLOOR_Y, 0.0f }, slab, TOY_WHITE);
	ShapeSetTexture(nullptr);
	ShapeDrawBox({ 0.0f, ROOM_CEILING_Y, 0.0f }, slab, TOY_WHITE);
	// 窓（Z の向きの2つの壁）。
	Shader_SetToyRoom(s, SHADER_TOY_MODE_WINDOW);
	ShapeSetTexture(m_ToyTextures[TOY_TEXTURE_WINDOW]);
	for (int side = -1; side <= 1; side += 2) {
		ShapeDrawBox({ 0.0f, WINDOW_CENTER_Y, side * WINDOW_Z * s }, { WINDOW_WIDTH * s, WINDOW_HEIGHT, WINDOW_THICKNESS * s }, TOY_WHITE);
	}
	ShapeSetTexture(nullptr);
	// Maya のセットと家具（面の向きがそろっていないので、裏の面も描く）。
	SetCullEnable(false);
	Shader_SetToyRoom(s, SHADER_TOY_MODE_SET);
	ModelDraw(m_ToySetModel, { 0.0f, 0.0f, 0.0f }, { s, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, s }, TOY_WHITE);
	Shader_SetToyRoom(s, SHADER_TOY_MODE_FURNITURE);
	for (int i = 0; i < TOY_FURNITURE_MAX; ++i) {
		const TOY_FURNITURE& f = TOY_FURNITURES[i];
		const float k = f.Size * s;
		const XMFLOAT3 xAxis = f.Turned ? XMFLOAT3{ 0.0f, 0.0f, k } : XMFLOAT3{ k, 0.0f, 0.0f };
		const XMFLOAT3 zAxis = f.Turned ? XMFLOAT3{ f.Flip ? -k : k, 0.0f, 0.0f } : XMFLOAT3{ 0.0f, 0.0f, k };
		ModelDraw(m_ToyFurnitureModels[i], { f.Position.x * s, f.Position.y, f.Position.z * s }, xAxis, { 0.0f, f.Size, 0.0f }, zAxis, TOY_WHITE);
	}
	SetCullEnable(true);
	Shader_SetFog(NO_FOG);
	Shader_SetLightEnable(true);
}

void Stage::DrawRegion(const STAGE_REGION& region) const
{
	const bool post = m_Map == STAGE_MAP_POST_OFFICE;
	XMFLOAT4 color = TOY_WHITE;	// 郵便局は白で描き、色はテクスチャとシェーダーで付ける（DrawTerrain）
	if (!post) {
		color = MARKET_SHORE_COLOR;
		switch (region.Surface) {
		case STAGE_SURFACE_RAMP: color = MARKET_RAMP_COLOR; break;
		case STAGE_SURFACE_LOW_ROAD: color = MARKET_LOW_COLOR; break;
		case STAGE_SURFACE_TRAM: color = MARKET_TRAM_COLOR; break;
		case STAGE_SURFACE_SHUTTER: color = MARKET_SHUTTER_COLOR; break;
		case STAGE_SURFACE_BASE: color = MARKET_BASE_COLOR; break;
		default: break;
		}
	}
	const float centerX = (region.MinX + region.MaxX) * 0.5f;
	const float centerZ = (region.MinZ + region.MaxZ) * 0.5f;
	const float width = region.MaxX - region.MinX;
	const float depth = region.MaxZ - region.MinZ;
	const int index = static_cast<int>(&region - m_Stage.Regions);
	const float solidBottom = GetSolidDrawBottom(index);

	if (region.SlopeX == 0.0f && region.SlopeZ == 0.0f) {
		// 平らな区画：実体なら下の床（なければ地盤の下面）から上面まで、片面の橋なら薄い板。
		const float top = region.BaseY;
		const float bottom = region.Solid ? solidBottom : top - BRIDGE_DRAW_THICKNESS;
		const float height = top - bottom;
		const float middle = (top + bottom) * 0.5f;
		if (height <= 0.0f) return;
		if (region.DiagonalLimit <= 0.0f) {
			// 先に調べる区画で、この上面より低い所がある区画（荷道・坂など）は、そこを除いて描く。
			// 除かないと、当たり判定のない見た目だけの床がその上にかぶさって隠してしまう。
			// 穴は、いちばん深い穴の底までにとどめ、その下は1つの箱で描く（下から見て継ぎ目が出ないように）。
			float holes[STAGE_REGION_MAX][4];
			int holeCount = 0;
			for (int i = 0; i < index; ++i) {
				const STAGE_REGION& other = m_Stage.Regions[i];
				if (!IsHole(other, region)) continue;
				holes[holeCount][0] = other.MinX; holes[holeCount][1] = other.MaxX;
				holes[holeCount][2] = other.MinZ; holes[holeCount][3] = other.MaxZ;
				++holeCount;
			}
			const float holeBottom = region.Solid && holeCount > 0 ? fminf(fmaxf(GetHoleBottom(index), bottom), top) : bottom;
			if (holeBottom > bottom) {
				ShapeDrawBox({ centerX, (holeBottom + bottom) * 0.5f, centerZ }, { width, holeBottom - bottom, depth }, color);
			}
			if (top <= holeBottom) return;
			float pieces[32][4];
			const int count = MapCalcSubtractRects(region.MinX, region.MaxX, region.MinZ, region.MaxZ, holes, holeCount, pieces, 32);
			for (int i = 0; i < count; ++i) {
				const float* r = pieces[i];
				ShapeDrawBox({ (r[0] + r[1]) * 0.5f, (top + holeBottom) * 0.5f, (r[2] + r[3]) * 0.5f }, { r[1] - r[0], top - holeBottom, r[3] - r[2] }, color);
			}
			return;
		}
		// 四隅を切り落とした八角形：十字の2つの箱と、切り口に沿った4本の箱で描く（原点が中心の区画だけ）。
		const float hx = region.MaxX, hz = region.MaxZ;
		const float cut = hx + hz - region.DiagonalLimit;	// 各辺から切り落とす長さ
		ShapeDrawBox({ 0.0f, middle, 0.0f }, { hx * 2.0f, height, (hz - cut) * 2.0f }, color);
		ShapeDrawBox({ 0.0f, middle, 0.0f }, { (hx - cut) * 2.0f, height, hz * 2.0f }, color);
		for (int corner = 0; corner < 4; ++corner) {
			const float sx = (corner & 1) ? 1.0f : -1.0f;
			const float sz = (corner & 2) ? 1.0f : -1.0f;
			const float shift = cut * 0.25f; // 切り口から内側へ、帯の幅の半分だけずらす
			ShapeDrawBoxAlong({ sx * ((hx - cut) - shift), middle, sz * (hz - shift) },
				{ sx * (hx - shift), middle, sz * ((hz - cut) - shift) }, cut / SQRT2, height, color);
		}
		// 郵便局は、箱の継ぎ目でテクスチャが切れないよう、上の面に八角形を1枚重ねる。
		if (post) ShapeDrawOctagonTop(hx, hz, cut, top + OCTAGON_TOP_LIFT, color);
		return;
	}

	const float centerTop = StageCalcRegionHeight(region, centerX, centerZ);
	if (region.Solid) {
		// 実体の坂：上面が当たり判定の式どおりに斜めの箱1つで、下の床（なければ地盤の下面）から描く。
		ShapeDrawSlopedBox(region.MinX, region.MaxX, region.MinZ, region.MaxZ, solidBottom,
			centerTop, region.SlopeX, region.SlopeZ, color);
		return;
	}
	// 片面の坂：上面に沿った板だけ。
	const bool alongX = region.SlopeX != 0.0f;
	const auto point = [&](float a) {
		const float x = alongX ? a : centerX;
		const float z = alongX ? centerZ : a;
		return XMFLOAT3{ x, StageCalcRegionHeight(region, x, z) - RAMP_SLAB_THICKNESS * 0.5f, z };
	};
	ShapeDrawBoxAlong(point(alongX ? region.MinX : region.MinZ), point(alongX ? region.MaxX : region.MaxZ),
		alongX ? depth : width, RAMP_SLAB_THICKNESS, color);
}

float Stage::GetRegionLow(const STAGE_REGION& region)
{
	// 上面は平面なので、いちばん低い所は四隅のどれか。
	return fminf(fminf(StageCalcRegionHeight(region, region.MinX, region.MinZ), StageCalcRegionHeight(region, region.MaxX, region.MinZ)),
		fminf(StageCalcRegionHeight(region, region.MinX, region.MaxZ), StageCalcRegionHeight(region, region.MaxX, region.MaxZ)));
}

bool Stage::IsHole(const STAGE_REGION& region, const STAGE_REGION& floor)
{
	const bool overlaps = region.MinX < floor.MaxX && region.MaxX > floor.MinX && region.MinZ < floor.MaxZ && region.MaxZ > floor.MinZ;
	return overlaps && GetRegionLow(region) < floor.BaseY - DRAW_HEIGHT_EPSILON;
}

float Stage::GetHoleBottom(int floorIndex) const
{
	const STAGE_REGION& floor = m_Stage.Regions[floorIndex];
	float bottom = floor.BaseY;
	for (int i = 0; i < floorIndex; ++i) {
		const STAGE_REGION& other = m_Stage.Regions[i];
		if (IsHole(other, floor)) bottom = fminf(bottom, GetRegionLow(other) - HOLE_FILL_THICKNESS);
	}
	return bottom;
}

float Stage::GetSolidDrawBottom(int index) const
{
	// あとに調べる平らな実体の区画（床）が、この区画の下を全部覆っていれば、床の上面（この区画が床の穴なら穴の底）から描けばよい。
	// 床は地盤の下面まで伸びているので、上に乗る区画まで地盤の下面へ伸ばすと、下から見たときに面が重なってちらつく。
	const STAGE_REGION& region = m_Stage.Regions[index];
	const float corners[4][2] = { { region.MinX, region.MinZ }, { region.MaxX, region.MinZ }, { region.MinX, region.MaxZ }, { region.MaxX, region.MaxZ } };
	for (int i = index + 1; i < m_Stage.RegionCount; ++i) {
		const STAGE_REGION& floor = m_Stage.Regions[i];
		if (!floor.Solid || floor.SlopeX != 0.0f || floor.SlopeZ != 0.0f) continue;
		bool covers = region.MinX >= floor.MinX && region.MaxX <= floor.MaxX && region.MinZ >= floor.MinZ && region.MaxZ <= floor.MaxZ;
		for (const auto& c : corners) {
			if (floor.DiagonalLimit > 0.0f && fabsf(c[0]) + fabsf(c[1]) > floor.DiagonalLimit) covers = false;
		}
		if (!covers) continue;
		if (!IsHole(region, floor)) return floor.BaseY;
		// 穴の区画は、床の穴の底から描く（穴の底は穴の区画のいちばん低い所以下になる）。床に穴を開けない床（八角形）は使わない。
		if (floor.DiagonalLimit <= 0.0f) return GetHoleBottom(i);
	}
	return m_Stage.GroundBottomY;
}

void Stage::DrawMarks(void) const
{
	const float s = m_Scale;
	const auto line = [](float x0, float z0, float x1, float z1, float y, float lineWidth, const XMFLOAT4& color) {
		ShapeDrawBoxAlong({ x0, y, z0 }, { x1, y, z1 }, lineWidth, MARK_LIFT, color);
	};
	if (m_Map == STAGE_MAP_POST_OFFICE) {
		// 外周の橙の帯（屋上の八角形のふちの内側に沿わせる）。
		const STAGE_REGION& roof = m_Stage.Regions[m_Stage.RegionCount - 1];
		const float h = roof.MaxX - POST_EDGE_WIDTH * 0.5f;
		const float c = roof.DiagonalLimit - POST_EDGE_WIDTH * 0.5f * SQRT2;
		const float corners[8][2] = { { -(c - h), h }, { -h, c - h }, { -h, -(c - h) }, { -(c - h), -h },
			{ c - h, -h }, { h, -(c - h) }, { h, c - h }, { c - h, h } };
		for (int i = 0; i < 8; ++i) {
			const float* a = corners[i];
			const float* b = corners[(i + 1) % 8];
			line(a[0], a[1], b[0], b[1], roof.BaseY + MARK_LIFT, POST_EDGE_WIDTH, POST_EDGE_COLOR);
		}
		// 荷送りベルト：中央を向く山形を3本ずつ。
		for (int i = 0; i < m_Stage.BeltCount; ++i) {
			const STAGE_BELT& belt = m_Stage.Belts[i];
			const float beltX = (belt.MinX + belt.MaxX) * 0.5f;
			const float beltZ = (belt.MinZ + belt.MaxZ) * 0.5f;
			ShapeSetTexture(m_ToyTextures[TOY_TEXTURE_BELT]);
			ShapeDrawBox({ beltX, MARK_LIFT * 0.5f, beltZ }, { belt.MaxX - belt.MinX, MARK_LIFT, belt.MaxZ - belt.MinZ }, TOY_WHITE);
			ShapeSetTexture(nullptr);
			const float toward = beltZ > 0.0f ? -1.0f : 1.0f; // 運ぶ向き
			const float halfX = (belt.MaxX - belt.MinX) * 0.35f;
			for (int k = 0; k < 3; ++k) {
				const float z = belt.MinZ + (belt.MaxZ - belt.MinZ) * (k + 0.5f) / 3.0f;
				const float tipZ = z + toward * halfX * 0.8f;
				line(beltX - halfX, z, beltX, tipZ, MARK_LIFT * 2.0f, 0.3f * s, BELT_ARROW_COLOR);
				line(beltX + halfX, z, beltX, tipZ, MARK_LIFT * 2.0f, 0.3f * s, BELT_ARROW_COLOR);
			}
		}
		return;
	}
	if (m_Map != STAGE_MAP_MARKET) return;
	// 地割れに面した岸の縁と、橋の落ちる側に、欠けた白線を引く。
	const auto dashed = [&](float x0, float z0, float x1, float z1, float y) {
		const float dx = x1 - x0, dz = z1 - z0;
		const float length = sqrtf(dx * dx + dz * dz);
		const int count = (int)(length / (MARKET_LINE_DASH * 2.0f * s));
		for (int i = 0; i < count; ++i) {
			const float t0 = (i * 2.0f * MARKET_LINE_DASH * s) / length;
			const float t1 = ((i * 2.0f + 1.0f) * MARKET_LINE_DASH * s) / length;
			line(x0 + dx * t0, z0 + dz * t0, x0 + dx * t1, z0 + dz * t1, y + MARK_LIFT, MARKET_LINE_WIDTH, MARKET_LINE_COLOR);
		}
	};
	const float inner = 4.0f * s + MARKET_LINE_WIDTH * 0.5f;
	const float sides[2] = { -1.0f, 1.0f };
	for (float side : sides) {
		const float x = side * inner;
		dashed(x, 4.0f * s, x, 10.0f * s, 0.0f);
		dashed(x, 14.0f * s, x, 24.0f * s, 0.0f);
		dashed(x, -10.0f * s, x, -4.0f * s, 0.0f);
		dashed(x, -24.0f * s, x, -14.0f * s, 0.0f);
		// 橋の長い辺（地割れの上の部分）。
		const float half = MARKET_LINE_WIDTH * 0.5f;
		dashed(-4.0f * s, side * (4.0f * s - half), 4.0f * s, side * (4.0f * s - half), -3.0f);
		dashed(-4.0f * s, side * (10.0f * s + half), 4.0f * s, side * (10.0f * s + half), 3.0f);
		dashed(-4.0f * s, side * (14.0f * s - half), 4.0f * s, side * (14.0f * s - half), 3.0f);
	}
	// 北の橋は市電の屋根：屋根の下に窓枠の帯を見せる（当たり判定はない）。
	ShapeDrawBox({ 0.0f, 3.0f - BRIDGE_DRAW_THICKNESS - 0.45f, 12.0f * s }, { 8.0f * s - 0.2f, 0.9f, 4.0f * s - 0.4f }, MARKET_TRAM_WINDOW_COLOR);
	// 南の橋は波板を継いだ板：上面に低い筋を入れる（当たり判定はない）。
	for (int k = 0; k < 6; ++k) {
		const float x = -4.0f * s + 8.0f * s * (k + 0.5f) / 6.0f;
		ShapeDrawBox({ x, 3.0f + MARK_LIFT, -12.0f * s }, { 0.12f, MARK_LIFT * 2.0f, 4.0f * s - 0.2f }, MARKET_BASE_COLOR);
	}
}

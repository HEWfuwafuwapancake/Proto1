#include "game/codex_menu.h"
#include "physics/armtutorialcalc.h"
#include "game/arm.h"
#include "render/shape.h"
#include "physics/podiumcalc.h"
#include "game/netsession.h"
#include "game/character.h"
#include "game/fighter.h"
#include "game/stage.h"
#include "audio/se.h"
#include "core/shader.h"
#include "input/action.h"
#include "render/backdrop.h"
#include "render/menucalc.h"
#include "render/number2d.h"
#include "render/quadcalc.h"
#include "render/text2d.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

// 調整用の値（1280×720 の共通座標。色はピンク・黄緑・紫と、ふち・影の濃い紫）
static constexpr XMFLOAT4 PINK{ 1.0f, 0.24f, 0.65f, 1.0f };
static constexpr XMFLOAT4 LIME{ 0.78f, 0.96f, 0.20f, 1.0f };
static constexpr XMFLOAT4 PURPLE{ 0.36f, 0.17f, 0.85f, 1.0f };
static constexpr XMFLOAT4 INK{ 0.10f, 0.04f, 0.18f, 1.0f };
static constexpr XMFLOAT4 WHITE{ 1.0f, 1.0f, 1.0f, 1.0f };
static constexpr XMFLOAT4 MUTED{ 0.42f, 0.34f, 0.52f, 1.0f }; // 白い地の上の薄い文字
static constexpr XMFLOAT4 BACKDROP_TINT{ 1.0f, 0.24f, 0.65f, 0.35f }; // ぼかした景色に重ねるピンク（濃いほど景色が見えにくい）
static constexpr float PI = 3.14159265f;
static constexpr float SLANT = 0.25f; // 斜めの帯の傾き（高さ1あたり上の辺が右へずれる量。約14度）
static constexpr float TEXT_SCALE = 1.35f; // 文字画像の上下の余白を見込み、文字を大きくする
static constexpr float POP_SECONDS = 0.22f; // 選んだボタンが弾む時間
static constexpr float POP_WIDTH = 60.0f; // 選んだボタンが右へ伸びる長さ
static constexpr float BUTTON_TEXT_PAD = 24.0f; // ボタンの見えている左端から項目名までの間
static constexpr float JUT_WIDTH = 10.0f; // 選んだボタンが右へ突き出す揺れの幅
static constexpr float JUT_SPEED = 4.5f; // 突き出す揺れの速さ
static constexpr float ORBIT_SECONDS = 70.0f; // 背景のカメラがステージを1周する秒数
static constexpr float ORBIT_RADIUS_SCALE = 1.7f; // 背景のカメラの水平の距離（浮島の大きい方の半分の何倍か）
static constexpr float ORBIT_HEIGHT_SCALE = 0.8f; // 背景のカメラの高さ（水平の距離の何倍か）
static constexpr float MARQUEE_SPEED = 70.0f; // タイトルの流れる文字の速さ（ピクセル/秒）
static constexpr float LOGO_STEP_SECONDS = 0.35f; // タイトルのロゴがカクッと揺れる間隔
static constexpr float LOGO_ANGLES[] = { -3.0f, -1.5f, -4.0f, -2.0f }; // ロゴの揺れの角度（度）
static constexpr float SHOWCASE_SECONDS = 4.0f; // タイトルのキャラを入れ替える間隔
static constexpr float PREVIEW_TURN_SECONDS = 12.0f; // キャラ選択で全身を見せる1回転の秒数
static constexpr float PREVIEW_START_YAW = 45.0f * PI / 180.0f; // キャラ選択に入ったときの、正面から回る向きと逆へ傾ける角度（画面の右斜め前を向く）
static constexpr float PREVIEW_BODY_HEIGHT = 2.0f; // キャラ共通の表示上の高さ
static constexpr float PREVIEW_VIEW_HEIGHT = 2.8f; // 上下と回転中の張り出しの余白を含む
static constexpr float FOOTER_Y = 670.0f; // 下の操作説明の帯
static constexpr float CARD_TURN = -3.0f * PI / 180.0f; // 右の説明のカードの傾き
static constexpr RECT2D INFO_CARD{ 760, 138, 450, 310 }; // 右の説明のカード
static constexpr float OPTION_TOP = 116.0f;
static constexpr float OPTION_GAP = 32.0f; // 17行が下の操作説明（FOOTER_Y）に重ならない間隔（116 ＋ 16 × 32 ＋ 29 ＝ 657）
static constexpr float OPTION_HEIGHT = 29.0f;
static constexpr const char* CONTROL_GUIDE_NAMES[CONTROL_GUIDE_COUNT] = { "オフ", "キーボード", "パッド" }; // 操作の表示の値
static constexpr float OPTION_VALUE_X = 456.0f; // 設定の値を書く位置
static constexpr float SOUND_TOP = 150.0f; // サウンドの画面の1行目
static constexpr float SOUND_GAP = 70.0f; // サウンドの画面の行の間隔
static constexpr float LOBBY_CARD_LEFT = 40.0f; // キャラ選択の 1P〜4P のカード
static constexpr float LOBBY_CARD_TOP = 118.0f;
static constexpr float LOBBY_CARD_WIDTH = 282.0f;
static constexpr float LOBBY_CARD_HEIGHT = 440.0f;
static constexpr float LOBBY_CARD_GAP = 14.0f;
static constexpr float LOBBY_STATUS_Y = 572.0f; // カードの下の「準備OK」などの行
static constexpr float LOBBY_BANNER_Y = 612.0f; // 「READY TO FIGHT」の帯
static constexpr float COST_LEFT = 40.0f; // 耐久の減る量の表の左端
static constexpr float COST_TOP = 178.0f; // 表の1行目
static constexpr float COST_GAP = 49.0f; // 表の行の間隔
static constexpr float COST_LABEL_WIDTH = 170.0f; // 表の腕の名前の列の幅
static constexpr float COST_CELL_WIDTH = 107.0f; // 表の数字の欄の幅
static constexpr float COST_ROW_WIDTH = 610.0f; // 表の行の帯の幅
static constexpr float COST_SCROLL_WIDTH = 6.0f; // スクロールの位置の棒の幅
static constexpr const char* MARQUEE_TEXT = "つかむ！ なげる！ ぶっ飛ばす！";
static constexpr const char* OPTION_NAMES[] = {
	"突進・移動技の距離", "吹っ飛びの強さ", "ハンマーのしびれ時間", "ダメージの倍率",
	"マップの広さ", "カプセルの出現量", "腕の耐久の持ち", "場外の壁の距離"
};
static constexpr const char* OPTION_HELP[][3] = {
	{ "長押しで使う移動技の距離を変えます。", "大きくすると、遠くまで踏み込めます。", "場外からの復帰にも影響します。" },
	{ "攻撃が当たったときの飛ぶ強さです。", "大きくすると、場外へ飛ばしやすくなります。", "ダメージの増え方は変わりません。" },
	{ "ハンマーの長押しでしびれる時間です。", "0 秒なら、しびれは発生しません。", "動きを止める長さを調整できます。" },
	{ "攻撃で増えるダメージ％の倍率です。", "大きくすると、短時間で％が上がります。", "腕ごとの基本ダメージに掛かります。" },
	{ "ステージ全体の広さを変えます。", "広いと移動に余裕が生まれます。", "狭いと相手と出会いやすくなります。" },
	{ "最初の個数と、追加される間隔です。", "多くすると、腕を拾いやすくなります。", "GAME ルールで使う設定です。" },
	{ "腕が壊れるまでの持ちを変えます。", "倍率が大きいほど、長く使えます。", "無制限なら、耐久が減りません。" },
	{ "ステージの外周から横の場外までの距離です。", "越えると、落ちたときと同じ場外です。", "端ぴったりは、端から出るとすぐ場外です。" }
};
static_assert(sizeof(OPTION_NAMES) / sizeof(OPTION_NAMES[0]) == TUNING_ITEM_COUNT, "OPTION_NAMES must match TUNING_ITEM");
static_assert(sizeof(OPTION_HELP) / sizeof(OPTION_HELP[0]) == TUNING_ITEM_COUNT, "OPTION_HELP must match TUNING_ITEM");
static constexpr const char* COST_COLUMNS[ARM_COST_ITEM_COUNT] = { "弱・当たり", "弱・外れ", "強・当たり", "強・外れ" };
static constexpr const char* COST_ROWS[ARM_COST_ROW_COUNT] = { "触手", "ハンマー", "ナックル", "レーザー", "刀", "モーニングスター", "槍", "ミサイル" };
static constexpr const char* COST_NOTES[ARM_COST_ROW_COUNT][2] = {
	{ "弱：つかんだ・足場に付いた", "強：回転" }, { "強：衝撃波", "" }, { "強：突進（空中も同じ）", "" },
	{ "弱：単発のレーザー銃", "強：溜めきった砲（貫通）" },
	{ "強・外れ：飛んだ瞬間に減る", "当たれば強・当たりとの差を足す" }, { "弱：扇　強：投げた鉄球", "回している間は減らない" },
	{ "弱：連撃の1段ごと", "強：急降下の範囲攻撃" },
	{ "1発ごとに16（持ちで割る）", "表では変えられない" }
};
static constexpr float PODIUM_CLIP_SECONDS = 0.9f; // 勝利・落胆のクリップを最後の姿勢で止める秒数
static constexpr float LAND_SECONDS = 0.35f; // 勝者の着地の姿勢を見せる秒数
static constexpr float FALL_HEIGHT = 4.5f; // 勝者が落ちてくる高さ
static constexpr float PODIUM_ARM_SCALE = 0.56f; // 結果の画面の腕の大きさの上限
static constexpr float SHAKE_SIZE = 0.035f; // 着地と文字の衝撃で画面を揺らす幅（画面の半分を 1 とする）
static constexpr float POSE_ROLL = 6.0f * PI / 180.0f; // 決めポーズのカメラの傾き
static constexpr float RING_SECONDS = 0.5f; // 着地の輪が広がって消える秒数
static constexpr int CRACK_COUNT = 9; // 着地の割れ目の数
static constexpr int DEBRIS_COUNT = 26; // 着地の破片の数
static constexpr int RAY_COUNT = 18; // 勝者の後ろの放射線の数
static constexpr float RAY_SPEED = 0.12f; // 放射線が回る速さ（ラジアン/秒）
static constexpr float PANEL_LEAN = 130.0f; // 引き分けのコマの傾き（上の辺が右へずれる量）
static constexpr float LOSER_X[] = { -2.35f, -3.3f, 0.1f }; // 負けた人が並ぶ左右の位置（マイナスが画面の右）
static constexpr float LOSER_Z = -1.6f; // 負けた人が並ぶ奥行き
static constexpr float RESULT_LEFT = 46.0f; // 順位の行の左端
static constexpr float RESULT_TOP = 136.0f; // 順位の1行目
static constexpr float RESULT_WIDTH = 500.0f; // 順位の行の幅
static constexpr float RESULT_HEIGHT = 56.0f; // 順位の行の高さ
static constexpr float RESULT_GAP = 72.0f; // 順位の行の間隔
static constexpr float AWARD_GAP = 46.0f; // 個人賞の行の間隔
static constexpr float MAP_CARD_LEFT = 40.0f; // マップ選択のカード
static constexpr float MAP_CARD_TOP = 118.0f;
static constexpr float MAP_CARD_WIDTH = 388.0f;
static constexpr float MAP_CARD_HEIGHT = 470.0f;
static constexpr float MAP_CARD_GAP = 18.0f;
static constexpr float MAP_PLAN_HEIGHT = 210.0f; // カードの中の上から見た図の高さ
static constexpr int MAP_CARDS_SHOWN = 3; // 一度に並べるマップのカードの数（選んだマップが入るように横へ送る）
// 並びは STAGE_MAP と同じ。
static constexpr const char* MAP_NAMES[STAGE_MAP_COUNT] = {
	"星くず郵便局", "放課後のプラモ机", "ネオンビル群", "コロシアム"
};
static constexpr const char* MAP_SUBTITLES[STAGE_MAP_COUNT] = {
	"子ども部屋　52 × 52", "プラモ工作部屋　60 × 48", "ネオン街の交差点　56 × 48", "古代の闘技場　直径 42"
};
static constexpr const char* MAP_HELP[STAGE_MAP_COUNT][3] = {
	{ "中央の仕分け台を奪い合う。", "屋根へはＧの輪で触手を押して上がる。", "ダッシュ板に乗ると中央へ飛ぶ。" },
	{ "折り尺・説明書・カッターの橋で対戦。", "机のすき間に落ちると場外。", "高い橋へはＧの輪で触手を押す。" },
	{ "ビルに囲まれた広い交差点で戦う。", "青いジャンプ台に乗ると屋上まで跳ぶ。", "外周から落ちると場外。" },
	{ "円い闘技場に石の柱が4本。", "柱は攻撃で倒れ、下にいる全員に当たる。", "倒れた柱は低い壁になって残る。" },
};
static constexpr const char* CPU_LEVEL_NAMES[VERSUS_CPU_LEVEL_COUNT] = { "ダミー", "CPU よわい", "CPU ふつう", "CPU つよい" };
static constexpr const char* MODE_NAMES[] = {
	"チュートリアル", "ひとりで遊ぶ", "オンラインを開催", "オンラインに参加", "オプション", "タイトルへ戻る"
};
static constexpr const char* MODE_SUBTITLES[] = {
	"約1分の操作練習", "CPU・ダミーと", "参加者を待つ", "IP を入力", "遊び心地", "最初の画面"
};
static constexpr const char* MODE_HELP[][3] = {
	{ "ジャンプ・ダッシュ・腕の操作を練習。", "カプセルを拾ってダミーに攻撃！", "約1分で何度でも遊べます。" },
	{ "決定した機器を 1P にして遊びます。", "空いている枠は CPU（強さ3段）かダミー。", "キャラ選択で 1P が選べます。" },
	{ "この PC をホストにして待機します。", "表示された IP を相手に伝えます。", "離れた相手とは Tailscale で接続。" },
	{ "ホストの IPv4 アドレスを入力します。", "接続後はロビーで参加を待ちます。", "ホストと同じ版のゲームを使います。" },
	{ "試合の遊び心地を調整できます。", "変更は次の試合から適用されます。", "オンラインはホストの設定を使用。" },
	{ "対戦方法は選び直せます。", "オプションは起動中そのまま保持。", "終了は Esc キーから行えます。" }
};

/// @brief 文字や四角を回す中心と角度（Angle が 0 なら回さない）
struct MENU_TURN
{
	float X; ///< 回す中心の横の位置
	float Y; ///< 回す中心の縦の位置
	float Angle; ///< 回す角度（ラジアン。プラスで画面の時計回り）
};
static constexpr MENU_TURN NO_TURN{ 0.0f, 0.0f, 0.0f };

static QUAD2D Turn(const QUAD2D& quad, const MENU_TURN& turn)
{
	return turn.Angle == 0.0f ? quad : QuadCalcRotate(quad, turn.X, turn.Y, turn.Angle);
}

static QUAD2D Move(QUAD2D quad, float dx, float dy)
{
	for (int i = 0; i < 4; ++i) {
		quad.X[i] += dx;
		quad.Y[i] += dy;
	}
	return quad;
}

static RECT2D Grow(const RECT2D& rect, float size)
{
	return { rect.X - size, rect.Y - size, rect.Width + size * 2.0f, rect.Height + size * 2.0f };
}

// 文字の横幅（height は Word・Shout に渡す高さ）。
static float TextWidth(const char* text, float height, TEXT2D_FONT font)
{
	return Text2DGetAspect(Text2DCreate(text, font)) * height * TEXT_SCALE;
}

static QUAD2D TextQuad(int id, float x, float y, float height, GLYPH_ALIGN align, const MENU_TURN& turn)
{
	const float drawHeight = height * TEXT_SCALE;
	const float width = Text2DGetAspect(id) * drawHeight;
	if (align == GLYPH_ALIGN_CENTER) x -= width * 0.5f;
	if (align == GLYPH_ALIGN_RIGHT) x -= width;
	return Turn(QuadCalcRect({ x, y, width, drawHeight }), turn);
}

// ふちのない文字。
static void Word(const char* text, float x, float y, float height, const XMFLOAT4& color,
	TEXT2D_FONT font = TEXT2D_FONT_BOLD, GLYPH_ALIGN align = GLYPH_ALIGN_LEFT, const MENU_TURN& turn = NO_TURN)
{
	const int id = Text2DCreate(text, font);
	Text2DDrawQuad(id, TextQuad(id, x, y, height, align, turn), color);
}

// 太いふちとずらした影のついた、ポップな見出しの文字。
static void Shout(const char* text, float x, float y, float height, const XMFLOAT4& fill, float outline, float shadow,
	GLYPH_ALIGN align = GLYPH_ALIGN_LEFT, const MENU_TURN& turn = NO_TURN)
{
	const int id = Text2DCreate(text, TEXT2D_FONT_POP);
	const QUAD2D quad = TextQuad(id, x, y, height, align, turn);
	if (shadow > 0.0f) {
		// 影も太くするため、影の位置でもふちと同じだけ広げて描く。
		for (int i = 0; i < 8; ++i) {
			const float angle = i * PI / 4.0f;
			Text2DDrawQuad(id, Move(quad, shadow + cosf(angle) * outline, shadow + sinf(angle) * outline), INK);
		}
	}
	for (int i = 0; i < 8; ++i) {
		const float angle = i * PI / 4.0f;
		Text2DDrawQuad(id, Move(quad, cosf(angle) * outline, sinf(angle) * outline), INK);
	}
	Text2DDrawQuad(id, quad, fill);
}

// 斜めの帯（ふち・ずらした影つき）。slant は高さ1あたりの傾き（0 なら傾けない）。
static void Bar(const RECT2D& rect, float slant, const XMFLOAT4& fill, float border, float shadow,
	const XMFLOAT4& shadowColor = INK, const MENU_TURN& turn = NO_TURN)
{
	if (shadow > 0.0f) {
		const RECT2D under = Grow({ rect.X + shadow, rect.Y + shadow, rect.Width, rect.Height }, border);
		Number2DDrawQuad(Turn(QuadCalcSkew(under, under.Height * slant), turn), shadowColor);
	}
	if (border > 0.0f) {
		const RECT2D edge = Grow(rect, border);
		Number2DDrawQuad(Turn(QuadCalcSkew(edge, edge.Height * slant), turn), INK);
	}
	Number2DDrawQuad(Turn(QuadCalcSkew(rect, rect.Height * slant), turn), fill);
}

// 表のスクロールの位置を縦の棒で見せる（全部の行が見えているときは出さない）。
static void ScrollBar(float x, float y, float height, int top, int shown, int count)
{
	if (shown <= 0 || count <= shown) return;
	const float thumbHeight = height * shown / count;
	const float thumbY = y + (height - thumbHeight) * top / (count - shown);
	Number2DDrawBox({ x, y, COST_SCROLL_WIDTH, height }, { INK.x, INK.y, INK.z, 0.35f });
	Number2DDrawBox({ x, thumbY, COST_SCROLL_WIDTH, thumbHeight }, LIME);
}

// 画面の端から端までの、傾いた帯（中心と太さで決める）。
static void Band(float centerX, float centerY, float thickness, float angle, const XMFLOAT4& color)
{
	const RECT2D rect{ centerX - 1100.0f, centerY - thickness * 0.5f, 2200.0f, thickness };
	Number2DDrawQuad(QuadCalcRotate(QuadCalcRect(rect), centerX, centerY, angle), color);
}

float CodexMenu::GetSeconds() const
{
	return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_PreviewStart).count();
}

float CodexMenu::GetPop() const
{
	const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - m_ChangeTime).count();
	return MenuCalcEaseOutBack(seconds / POP_SECONDS);
}

void CodexMenu::Initialize()
{
	Finalize();
	for (int i = 0; i < CHARACTER_COUNT; ++i) {
		const auto& character = CHARACTER_DATA::Get(static_cast<CHARACTER_TYPE>(i));
		std::array<const char*, static_cast<size_t>(SKINNED_CLIP::Count)> paths{};
		// 通常のプレビューと表彰台でモデルを共有する。
		static constexpr const char* podiumFiles[CHARACTER_COUNT][2] = {
			{ "assets/models/mekagirl_victory.fbx", "assets/models/mekagirl_runnerup.fbx" },
			{ "assets/models/gotsurobo_victory.fbx", "assets/models/gotsurobo_runnerup.fbx" },
			{ "assets/models/rg123_victory.fbx", "assets/models/rg123_runnerup.fbx" },
		};
		paths[static_cast<size_t>(SKINNED_CLIP::Victory)] = podiumFiles[i][0];
		paths[static_cast<size_t>(SKINNED_CLIP::RunnerUp)] = podiumFiles[i][1];
		for (size_t clip = 0; clip < 4; ++clip) paths[clip] = character.Paths[clip];
		// 勝者が落ちてきて着地する動き
		for (SKINNED_CLIP clip : { SKINNED_CLIP::Fall, SKINNED_CLIP::Land }) paths[static_cast<size_t>(clip)] = character.Paths[static_cast<size_t>(clip)];
		if (m_PreviewModels[i].Load(paths, character.Bones)) m_PreviewModels[i].Reset(m_PreviewPoses[i]);
	}
	m_PreviewStart = std::chrono::steady_clock::now();
	m_ChangeTime = m_PreviewStart;
	m_LobbyStart = m_PreviewStart;
	BackdropInitialize();
	// くり返し表示する説明は、最初に画像へ変えておく。Text2D が画像の寿命を管理する。
	for (const auto& lines : OPTION_HELP) for (const auto* text : lines) Text2DCreate(text, TEXT2D_FONT_BOLD);
	for (const auto* name : OPTION_NAMES) Text2DCreate(name, TEXT2D_FONT_BOLD);
	for (const auto* name : MODE_NAMES) Text2DCreate(name, TEXT2D_FONT_POP);
	for (const auto& lines : MODE_HELP) for (const auto* text : lines) Text2DCreate(text, TEXT2D_FONT_BOLD);
	Text2DCreate(MARQUEE_TEXT, TEXT2D_FONT_POP);
}

void CodexMenu::Finalize()
{
	for (auto& model : m_PreviewModels) model.Finalize();
	for (auto& pose : m_PreviewPoses) pose = {};
	for (auto& pose : m_PodiumPoses) pose = {};
	for (auto& pair : m_PodiumArms) for (auto& arm : pair) arm = nullptr;
	BackdropFinalize();
}

void CodexMenu::Update(const SceneCalc& scene)
{
	if (scene.GetScene() == m_LastScene && scene.GetCursor() == m_LastCursor && scene.GetMap() == m_LastMap) return;
	if (scene.GetScene() == SCENE_TITLE && m_LastScene != SCENE_TITLE) m_LobbyStart = std::chrono::steady_clock::now();
	m_LastScene = scene.GetScene();
	m_LastCursor = scene.GetCursor();
	m_LastMap = scene.GetMap();
	m_ChangeTime = std::chrono::steady_clock::now();
}

void CodexMenu::SetBackdropCamera(const STAGE& stage) const
{
	const MENU_POINT center{ stage.CenterX, stage.TopY, stage.CenterZ };
	const float radius = (std::max)(stage.HalfWidth, stage.HalfDepth) * ORBIT_RADIUS_SCALE;
	const MENU_POINT eye = MenuCalcOrbitEye(GetSeconds(), center, radius, radius * ORBIT_HEIGHT_SCALE, ORBIT_SECONDS);
	Shader_SetViewMatrix(XMMatrixLookAtLH(XMVectorSet(eye.X, eye.Y, eye.Z, 1.0f),
		XMVectorSet(center.X, center.Y, center.Z, 1.0f), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)));
	Shader_SetProjectionMatrix(XMMatrixPerspectiveFovLH(XMConvertToRadians(55.0f),
		static_cast<float>(BACKDROP_WIDTH) / static_cast<float>(BACKDROP_HEIGHT), 0.1f, radius * 6.0f));
}

void CodexMenu::DrawCharacterPreview(CHARACTER_TYPE character, const RECT2D& area, float yaw, float viewHeight, int slot) const
{
	DrawModelPreview(m_PreviewModels[character], m_PreviewPoses[character], character, area, yaw, viewHeight, slot);
}

void CodexMenu::DrawModelPreview(const SkinnedModel& model, const SKINNED_POSE& pose, CHARACTER_TYPE character,
	const RECT2D& area, float yaw, float viewHeight, int slot)
{
	if (!model.IsLoaded()) {
		Word("モデルを読み込めません", area.X + 10, area.Y + area.Height * 0.5f, 15, MUTED);
		return;
	}
	const auto& data = CHARACTER_DATA::Get(character);
	const float scale = PREVIEW_BODY_HEIGHT / data.ModelHeight;
	const XMMATRIX world = XMMatrixScaling(scale, scale, scale)
		* XMMatrixRotationY(data.ModelYaw + yaw)
		* XMMatrixTranslation(0.0f, -data.ModelFootY * scale, 0.0f);
	// カード同士は重ならず、フレーム先頭の Clear で深度も消されている。
	SetViewport(area.X, area.Y, area.Width, area.Height);
	SetDepthEnable(true);
	Shader_SetViewMatrix(XMMatrixLookAtLH(XMVectorSet(0.0f, 1.3f, 4.5f, 1.0f),
		XMVectorSet(0.0f, 1.0f, 0.0f, 1.0f), XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)));
	Shader_SetProjectionMatrix(XMMatrixOrthographicLH(viewHeight * area.Width / area.Height, viewHeight, 0.1f, 20.0f));
	LIGHT light{};
	light.Enable = TRUE;
	light.Direction = { 0.5f, -1.0f, -0.8f, 0.0f };
	light.Diffuse = { 0.85f, 0.85f, 0.9f, 1.0f };
	light.Ambient = { 0.45f, 0.42f, 0.48f, 1.0f };
	Shader_SetLight(light);
	model.Draw(pose, world, slot >= 0 ? Fighter::GetPlayerColor(slot) : WHITE);
	// 後続のカード・文字・通信警告を、通常の2D描画へ戻す。
	SetViewport(0.0f, 0.0f, static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT));
	SetDepthEnable(false);
	light.Enable = FALSE;
	Shader_SetLight(light);
	Shader_Begin();
	Shader_Set2DMatrix();
}

void CodexMenu::Background() const
{
	// ぼかした景色が作れなかったときもピンクの地になるよう、先に塗っておく。
	Number2DDrawBox({ 0, 0, 1280, 720 }, PINK);
	BackdropDraw(WHITE);
	Number2DDrawBox({ 0, 0, 1280, 720 }, BACKDROP_TINT);
}

void CodexMenu::Header(const char* title, const char* eyebrow) const
{
	const float titleWidth = TextWidth(title, 34, TEXT2D_FONT_POP);
	const float eyebrowWidth = TextWidth(eyebrow, 15, TEXT2D_FONT_BOLD);
	Bar({ -40, 22, 104 + titleWidth + 22 + eyebrowWidth + 40, 66 }, SLANT, INK, 0, 0);
	Word(title, 64, 28, 34, LIME, TEXT2D_FONT_POP);
	Word(eyebrow, 64 + titleWidth + 22, 52, 15, WHITE);
}

void CodexMenu::Footer(const char* help) const
{
	Number2DDrawBox({ 0, FOOTER_Y, 1280, 720 - FOOTER_Y }, INK);
	Number2DDrawBox({ 0, FOOTER_Y, 1280, 4 }, LIME);
	Word(help, 40, FOOTER_Y + 14, 16, WHITE);
	Word("Esc  終了  /  F11  全画面", 1240, FOOTER_Y + 16, 13, LIME, TEXT2D_FONT_BOLD, GLYPH_ALIGN_RIGHT);
}

void CodexMenu::Button(const char* title, const char* subtitle, bool selected, bool dark,
	float x, float y, float width, float height, float growWidth) const
{
	// 選んだボタンは黄緑にして右へ伸ばし、弾んだあとも小さく突き出し続ける。
	const float jut = selected ? JUT_WIDTH * fabsf(sinf(GetSeconds() * JUT_SPEED)) : 0.0f;
	const float grow = selected ? growWidth * GetPop() : 0.0f;
	const XMFLOAT4 fill = selected ? LIME : dark ? PURPLE : WHITE;
	const XMFLOAT4 ink = dark && !selected ? WHITE : INK;
	Bar({ x + jut, y, width + grow, height }, SLANT, fill, 4, selected ? 9.0f : 5.0f);
	// 項目名は、帯の高さの真ん中での左端（画面の左へはみ出す帯は画面の端）から少し空けて置き、帯と一緒に揺らす。
	const float visibleLeft = (std::max)(x + height * SLANT * 0.5f, 0.0f);
	const float textX = visibleLeft + jut + BUTTON_TEXT_PAD;
	const float titleHeight = height * (subtitle[0] ? 0.42f : 0.46f);
	Word(title, textX, y + (height - titleHeight * TEXT_SCALE) * 0.5f, titleHeight, ink, TEXT2D_FONT_POP);
	if (subtitle[0]) {
		const float titleWidth = TextWidth(title, titleHeight, TEXT2D_FONT_POP);
		Word(subtitle, textX + titleWidth + 16, y + height * 0.5f - 8, 13, selected ? PURPLE : dark ? WHITE : MUTED);
	}
}

void CodexMenu::InfoCard(const RECT2D& area, const char* title, const char* line1, const char* line2, const char* line3) const
{
	// 白いカードを少し傾け、紫のずらした影と、上にテープを貼る。
	const MENU_TURN turn{ area.X + area.Width * 0.5f, area.Y + area.Height * 0.5f, CARD_TURN };
	Bar(area, 0.0f, WHITE, 5, 14, PURPLE, turn);
	Bar({ area.X + area.Width * 0.35f, area.Y - 18, 120, 34 }, 0.0f, { LIME.x, LIME.y, LIME.z, 0.85f }, 0, 0, INK,
		{ area.X + area.Width * 0.35f + 60, area.Y, 4.0f * PI / 180.0f });
	Word(title, area.X + 28, area.Y + 30, 30, INK, TEXT2D_FONT_POP, GLYPH_ALIGN_LEFT, turn);
	Bar({ area.X + 28, area.Y + 84, 70, 6 }, 0.0f, PINK, 0, 0, INK, turn);
	const char* lines[] = { line1, line2, line3 };
	for (int i = 0; i < 3; ++i) {
		// 空の行は描かない（耐久の表の説明は1行だけの腕がある）。
		if (lines[i][0]) Word(lines[i], area.X + 28, area.Y + 110 + i * 40.0f, 18, i == 0 ? INK : MUTED, TEXT2D_FONT_BOLD, GLYPH_ALIGN_LEFT, turn);
	}
}

void CodexMenu::DrawTitle(const SceneCalc& scene, const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters) const
{
	const float seconds = GetSeconds();
	const float bandAngle = -8.0f * PI / 180.0f;
	// 斜めの黄緑の帯と、文字が流れる紫の帯。
	Band(640, 300, 204, bandAngle, INK);
	Band(640, 300, 190, bandAngle, LIME);
	Band(640, 446, 46, bandAngle, PURPLE);
	const float step = TextWidth(MARQUEE_TEXT, 19, TEXT2D_FONT_POP) + 40.0f;
	// 「光と揺れをおさえる」なら流さずに止めておく（動く文字は目で追いにくい）。
	const float scroll = m_Calm ? 0.0f : std::fmod(seconds * MARQUEE_SPEED, step);
	for (int i = -5; i <= 5; ++i) {
		Word(MARQUEE_TEXT, 640 + i * step - scroll, 446 - 13, 19, WHITE, TEXT2D_FONT_POP, GLYPH_ALIGN_LEFT, { 640, 446, bandAngle });
	}

	// 右：キャラを切り抜いて貼ったようなカード（キャラを順に入れ替える）。
	const RECT2D card{ 850, 70, 360, 330 };
	const MENU_TURN cardTurn{ card.X + card.Width * 0.5f, card.Y + card.Height * 0.5f, 5.0f * PI / 180.0f };
	Bar(card, 0.0f, WHITE, 5, 12, INK, cardTurn);
	const int shown = static_cast<int>(seconds / SHOWCASE_SECONDS) % CHARACTER_COUNT;
	const CHARACTER_TYPE character = static_cast<CHARACTER_TYPE>(shown);
	DrawCharacterPreview(character, { card.X + 40, card.Y + 14, card.Width - 80, card.Height - 64 }, 0.35f * sinf(seconds * 0.8f), 2.4f);
	Word(CHARACTER_DATA::Get(character).Name, card.X + card.Width * 0.5f, card.Y + card.Height - 46, 20, INK,
		TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER, cardTurn);
	Bar({ card.X + 130, card.Y - 16, 110, 34 }, 0.0f, { 1.0f, 1.0f, 1.0f, 0.75f }, 0, 0, INK, { card.X + 185, card.Y, -6.0f * PI / 180.0f });
	(void)characters;

	// ロゴ：カクッカクッと小さく揺れる。
	const int logoStep = static_cast<int>(seconds / LOGO_STEP_SECONDS) % 4;
	const MENU_TURN logoTurn{ 380, 260, LOGO_ANGLES[logoStep] * PI / 180.0f };
	Shout("ブラキオン", 70, 140, 88, WHITE, 7, 9, GLYPH_ALIGN_LEFT, logoTurn);
	Shout("ファイト", 130, 262, 88, LIME, 7, 9, GLYPH_ALIGN_LEFT, logoTurn);
	Bar({ 560, 300, 236, 40 }, 0.0f, INK, 0, 0, INK, { 678, 320, 10.0f * PI / 180.0f });
	Word("BRACHION FIGHT", 678, 304, 20, LIME, TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER, { 678, 320, 10.0f * PI / 180.0f });
	const MENU_TURN catchTurn{ 230, 72, -4.0f * PI / 180.0f };
	Bar({ 96, 52, 270, 42 }, 0.0f, WHITE, 4, 6, INK, catchTurn);
	Word("変な腕でぶっ飛ばせ！", 231, 58, 21, INK, TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER, catchTurn);

	Button("ゲームを始める", "対戦方法 → キャラ", scene.GetCursor() == 0, false, -40, 520, 560, 66, POP_WIDTH);
	Button("オプション", "遊び心地を調整", scene.GetCursor() == 1, true, -40, 598, 460, 54, POP_WIDTH);
	Footer("↑↓ / W S / 左スティック  選ぶ    Enter / ○  決定");
}

void CodexMenu::DrawModeSelect(const SceneCalc& scene) const
{
	Header("あそびかた", "MODE SELECT");
	Bar({ 1010, 34, 220, 36 }, SLANT, WHITE, 3, 5);
	Word(scene.GetCursor() == MODE_ITEM_TUTORIAL ? "あそびかたブック" : "STEP 1 / 2  キャラへ",
		1120, 41, 15, INK, TEXT2D_FONT_BOLD, GLYPH_ALIGN_CENTER);
	static constexpr float WIDTHS[MODE_ITEM_COUNT] = { 560, 540, 520, 500, 440, 420 };
	float y = 128.0f;
	for (int i = 0; i < MODE_ITEM_COUNT; ++i) {
		const bool settings = i >= MODE_ITEM_OPTIONS; // オプション・戻るは小さな紫のボタン
		const float height = settings ? 48.0f : 58.0f;
		Button(MODE_NAMES[i], MODE_SUBTITLES[i], scene.GetCursor() == i, settings, -40, y, WIDTHS[i], height, POP_WIDTH);
		y += height + 12.0f;
	}
	const int cursor = scene.GetCursor();
	InfoCard(INFO_CARD, MODE_NAMES[cursor], MODE_HELP[cursor][0], MODE_HELP[cursor][1], MODE_HELP[cursor][2]);
	Bar({ INFO_CARD.X + 10, INFO_CARD.Y + INFO_CARD.Height + 30, 420, 40 }, SLANT, INK, 0, 0);
	Word(cursor == MODE_ITEM_TUTORIAL ? "本を開いて、ミオと練習しよう！" : "次はキャラ選択。ルールもそこで選びます。", INFO_CARD.X + 30, INFO_CARD.Y + INFO_CARD.Height + 38, 16, LIME);
	Footer("↑↓ / W S / 左スティック  選ぶ    Enter / ○  決定    Backspace / ×  戻る");
}

void CodexMenu::DrawJoinAddress(const SessionAddressCalc& address) const
{
	Header("オンラインに参加", "JOIN / HOST ADDRESS");
	Bar({ 40, 150, 330, 44 }, SLANT, INK, 0, 0);
	Word("ホストの IPv4 アドレス", 64, 158, 20, WHITE);
	for (int part = 0; part < 4; ++part) {
		const float x = 64 + part * 150.0f;
		const bool selected = part == address.GetCursor();
		Bar({ x, 236 - (selected ? 6.0f : 0.0f), 124, 84 }, SLANT, selected ? LIME : WHITE, 4, selected ? 9.0f : 5.0f);
		Word(address.GetPart(part).c_str(), x + 62, 256 - (selected ? 6.0f : 0.0f), 32, INK, TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER);
		if (part < 3) Shout(".", x + 136, 280, 30, WHITE, 3, 0);
	}
	const bool valid = address.IsValid();
	Bar({ 40, 362, valid ? 300.0f : 470.0f, 46 }, SLANT, valid ? LIME : WHITE, 4, 6);
	Word(valid ? "Enter / ○ で接続する" : "各区切りに 0 ～ 255 を入力してください", 64, 371, 19, INK, TEXT2D_FONT_POP);
	Word("Backspace は削除 / 空欄から戻る", 64, 436, 17, INK);
	InfoCard(INFO_CARD, "ホストに IP を聞こう",
		"キーボードで数字とピリオドを入力。", "パッドは左右で区切り、上下で数値変更。", "離れた相手とは Tailscale で接続します。");
	Footer("←→ / 左スティック  区切りを選ぶ    十字キー↑↓  数値を変える    Enter / ○  接続    ×  戻る");
}

void CodexMenu::DrawOptions(const SceneCalc& scene, const MATCH_TUNING& tuning, bool saved, CONTROL_GUIDE controlGuide, int tutorialLimit) const
{
	Header("オプション", "OPTIONS / MATCH SETTINGS");
	const float jut = JUT_WIDTH * fabsf(sinf(GetSeconds() * JUT_SPEED));
	for (int i = 0; i < OPTION_ITEM_COUNT; ++i) {
		const float y = OPTION_TOP + i * OPTION_GAP;
		const bool selected = scene.GetCursor() == i;
		const bool command = i >= OPTION_ITEM_SOUND; // サウンド・表を開く・標準に戻す・戻る
		const float x = -30.0f + (selected ? jut : 0.0f);
		Bar({ x, y, 620 + (selected ? POP_WIDTH * 0.5f * GetPop() : 0.0f), OPTION_HEIGHT }, SLANT,
			selected ? LIME : command ? PURPLE : WHITE, 3, selected ? 7.0f : 4.0f);
		const XMFLOAT4 ink = command && !selected ? WHITE : INK;
		const char* name = i < TUNING_ITEM_COUNT ? OPTION_NAMES[i] : i == OPTION_ITEM_LOOK_SENSITIVITY ? "視点感度"
			: i == OPTION_ITEM_CONTROL_GUIDE ? "操作の表示" : i == OPTION_ITEM_CALM ? "光と揺れをおさえる" : i == OPTION_ITEM_TUTORIAL_LIMIT ? "終盤のチュートリアル再生上限" : i == OPTION_ITEM_SOUND ? "サウンド" : i == OPTION_ITEM_ARM_COSTS ? "腕の耐久の減る量"
			: i == OPTION_ITEM_SAVE ? "保存する" : i == OPTION_ITEM_RESET ? "標準に戻す" : "戻る";
		Word(name, x + 64, y + 7, 17, ink);
		char value[80] = "";
		if (i == OPTION_ITEM_ARM_COSTS) sprintf_s(value, "表を開く >");
		else if (i == OPTION_ITEM_SOUND) sprintf_s(value, "音量を開く >");
		else if (i == OPTION_ITEM_SAVE) sprintf_s(value, saved ? "保存済み" : "未保存の変更あり");
		else if (i == OPTION_ITEM_LOOK_SENSITIVITY) sprintf_s(value, "× %.2f", ActionGetLookSensitivity());
		else if (i == OPTION_ITEM_CONTROL_GUIDE) sprintf_s(value, "%s", CONTROL_GUIDE_NAMES[controlGuide]);
		else if (i == OPTION_ITEM_CALM) sprintf_s(value, "%s", m_Calm ? "オン" : "オフ");
		else if (i == OPTION_ITEM_TUTORIAL_LIMIT) sprintf_s(value, "%d 回", tutorialLimit);
		else if (i < TUNING_ITEM_COUNT) {
			const auto item = static_cast<TUNING_ITEM>(i);
			if (item == TUNING_ARM_USES && TuningCalcIsUnlimitedUses(tuning)) sprintf_s(value, "無制限");
			else if (item == TUNING_HAMMER_STUN) sprintf_s(value, "%.1f 秒", TuningCalcValue(tuning, item));
			else if (item == TUNING_CAPSULES) sprintf_s(value, "%d 個 / %.1f 秒", TuningCalcCapsuleCount(tuning), TuningCalcCapsuleSeconds(tuning));
			else if (item == TUNING_RING_OUT) {
				const float distance = TuningCalcValue(tuning, item);
				if (distance <= 0.0f) sprintf_s(value, "端ぴったり");
				else sprintf_s(value, "%.1f m", distance);
			}
			else sprintf_s(value, "× %.2f", TuningCalcValue(tuning, item));
		}
		// 保存していない変更があれば、保存の行の値を黄緑で目立たせる（選んでいる行は黄緑の帯なので紫のまま）。
		const XMFLOAT4 valueInk = selected ? PURPLE : (i == OPTION_ITEM_SAVE && !saved) ? LIME : ink;
		if (value[0]) Word(value, x + OPTION_VALUE_X, y + 6, 18, valueInk, TEXT2D_FONT_POP);
		if (selected && i <= OPTION_ITEM_TUTORIAL_LIMIT) Word("<", x + OPTION_VALUE_X - 30, y + 6, 18, PURPLE, TEXT2D_FONT_POP);
	}
	const int selected = scene.GetCursor();
	const MENU_TURN turn{ INFO_CARD.X + INFO_CARD.Width * 0.5f, INFO_CARD.Y + INFO_CARD.Height * 0.5f, CARD_TURN };
	int levels = 0;
	int level = 0;
	if (selected < TUNING_ITEM_COUNT) {
		InfoCard(INFO_CARD, OPTION_NAMES[selected], OPTION_HELP[selected][0], OPTION_HELP[selected][1], OPTION_HELP[selected][2]);
		levels = TuningCalcLevelCount(static_cast<TUNING_ITEM>(selected));
		level = tuning.Levels[selected];
	}
	else if (selected == OPTION_ITEM_LOOK_SENSITIVITY) {
		InfoCard(INFO_CARD, "視点感度", "カメラを回す速さの倍率です。", "マウス・矢印キー・右スティックに効きます。",
			"この PC だけの設定で、すぐに効きます。");
		levels = ActionGetLookSensitivityLevelCount();
		level = ActionGetLookSensitivityLevel();
	}
	else if (selected == OPTION_ITEM_CONTROL_GUIDE) InfoCard(INFO_CARD, "操作の表示",
		"試合中、画面の右に操作の一覧を出します。", "キーボードかパッドのボタン名を選べます。", "この PC だけの設定で、すぐに効きます。");
	else if (selected == OPTION_ITEM_CALM) InfoCard(INFO_CARD, "光と揺れをおさえる",
		"画面が白く光る・集中線・画面の揺れを弱くし、", "点滅や文字の震えを止めます。まぶしいときに。", "この PC だけの設定で、すぐに効きます。");
	else if (selected == OPTION_ITEM_TUTORIAL_LIMIT) {
		InfoCard(INFO_CARD, "終盤のチュートリアル再生上限", "残り 60 秒から、同じ腕の使い方の映像を", "1試合で何回まで流すかです（最強アームは除く）。",
			"この PC だけの設定で、次の試合から効きます。");
		levels = ArmTutorialRule::LATE_LIMIT_MAX + 1;
		level = tutorialLimit;
	}
	else if (selected == OPTION_ITEM_SOUND) InfoCard(INFO_CARD, "サウンド",
		"全体・メニュー・戦闘の音量を", "それぞれ変えられます。Enter / ○ で開きます。", "この PC だけの設定で、すぐに効きます。");
	else if (selected == OPTION_ITEM_SAVE) InfoCard(INFO_CARD, "設定を保存する",
		"今の設定をすべてファイルに保存します。", "次に起動したときも同じ設定で始まります。", "サウンドの音量も、ここで一緒に保存します。");
	else if (selected == OPTION_ITEM_ARM_COSTS) InfoCard(INFO_CARD, "腕の耐久の減る量",
		"攻撃ごとに耐久が減る量の表です。", "Enter / ○ で表を開きます。", "オンラインははじめの値を使います。");
	else InfoCard(INFO_CARD, selected == OPTION_ITEM_RESET ? "標準設定に戻す" : "設定を閉じる",
		selected == OPTION_ITEM_RESET ? "すべての項目と表を標準へ戻します。" : "変更した値は、そのまま保持されます。",
		"Enter / ○ で決定します。", "次の起動にも残すときは「保存する」を選びます。");
	// 段のメーター：今の段までを黄緑、残りを薄い紫の斜めの四角で並べる。
	if (levels > 0) {
		const float width = 380.0f / levels;
		for (int i = 0; i < levels; ++i) {
			const RECT2D cell{ INFO_CARD.X + 34 + i * width, INFO_CARD.Y + 246, width - 8, 26 };
			Bar(cell, SLANT, i <= level ? LIME : XMFLOAT4{ 0.85f, 0.80f, 0.92f, 1.0f }, i <= level ? 2.0f : 0.0f, 0, INK, turn);
		}
	}
	Bar({ INFO_CARD.X + 10, INFO_CARD.Y + INFO_CARD.Height + 30, 330, 40 }, SLANT, INK, 0, 0);
	Word("変更は次の試合から適用", INFO_CARD.X + 30, INFO_CARD.Y + INFO_CARD.Height + 37, 18, LIME, TEXT2D_FONT_POP);
	Word("オンラインはホストの設定を全員に適用します。", INFO_CARD.X + 20, INFO_CARD.Y + INFO_CARD.Height + 86, 15, INK);
	Footer("↑↓ / W S / 左スティック  選ぶ    ←→ / 十字キー  変える    Enter / ○  決定    Backspace / ×  戻る");
}

void CodexMenu::DrawSound(const SceneCalc& scene) const
{
	Header("サウンド", "OPTIONS / SOUND");
	static constexpr const char* NAMES[SOUND_ITEM_COUNT] = { "全体", "メニューの音", "戦闘の効果音", "BGM", "戻る" };
	static constexpr const char* HELP[SOUND_ITEM_COUNT][3] = {
		{ "すべての音の大きさです。", "下の3つのジャンルにも掛かります。", "" },
		{ "決定・戻るなどの音です。", "", "" },
		{ "腕の攻撃や環境音の大きさです。", "", "" },
		{ "メニューと試合中の曲の大きさです。", "", "" },
		{ "オプションへ戻る", "変更した値は、そのまま保持されます。", "" },
	};
	const float jut = JUT_WIDTH * fabsf(sinf(GetSeconds() * JUT_SPEED));
	const int selected = scene.GetCursor();
	for (int i = 0; i < SOUND_ITEM_COUNT; ++i) {
		const float y = SOUND_TOP + i * SOUND_GAP;
		const bool isSelected = selected == i;
		const bool command = i == SOUND_ITEM_BACK;
		const float x = -30.0f + (isSelected ? jut : 0.0f);
		Bar({ x, y, 620 + (isSelected ? POP_WIDTH * 0.5f * GetPop() : 0.0f), OPTION_HEIGHT + 8 }, SLANT,
			isSelected ? LIME : command ? PURPLE : WHITE, 3, isSelected ? 7.0f : 4.0f);
		const XMFLOAT4 ink = command && !isSelected ? WHITE : INK;
		Word(NAMES[i], x + 64, y + 11, 19, ink);
		if (command) continue;
		const auto volume = static_cast<SE_VOLUME>(i);
		char value[16];
		sprintf_s(value, "%d %%", SeGetVolumePercent(volume));
		Word(value, x + OPTION_VALUE_X, y + 10, 20, isSelected ? PURPLE : ink, TEXT2D_FONT_POP);
		if (isSelected) Word("<", x + OPTION_VALUE_X - 30, y + 10, 20, PURPLE, TEXT2D_FONT_POP);
	}
	InfoCard(INFO_CARD, NAMES[selected], HELP[selected][0], HELP[selected][1], HELP[selected][2]);
#ifdef _DEBUG
	Bar({ 24, 500, 570, 86 }, SLANT, INK, 0, 0);
	Word(SePreviewLabel(), 46, 512, 16, LIME);
	Word("PgUp / PgDn  前後   Shift  10音   Home  再生   End  停止", 46, 548, 14, WHITE);
#endif
	// 段のメーター（オプションの画面と同じ形）。
	if (selected < SOUND_ITEM_BACK) {
		const MENU_TURN turn{ INFO_CARD.X + INFO_CARD.Width * 0.5f, INFO_CARD.Y + INFO_CARD.Height * 0.5f, CARD_TURN };
		// 0% の段はマスにしない（10段なら 80% で10マス中8マス）。
		const int cells = SeGetVolumeLevelCount() - 1;
		const int level = SeGetVolumeLevel(static_cast<SE_VOLUME>(selected));
		const float width = 380.0f / cells;
		for (int i = 0; i < cells; ++i) {
			const RECT2D cell{ INFO_CARD.X + 34 + i * width, INFO_CARD.Y + 246, width - 8, 26 };
			const bool on = i < level;
			Bar(cell, SLANT, on ? LIME : XMFLOAT4{ 0.85f, 0.80f, 0.92f, 1.0f }, on ? 2.0f : 0.0f, 0, INK, turn);
		}
	}
	Bar({ INFO_CARD.X + 10, INFO_CARD.Y + INFO_CARD.Height + 30, 330, 40 }, SLANT, INK, 0, 0);
	Word("変えるとすぐに効きます", INFO_CARD.X + 30, INFO_CARD.Y + INFO_CARD.Height + 37, 18, LIME, TEXT2D_FONT_POP);
	Word("この PC だけの設定です。オプションの「保存する」で残せます。", INFO_CARD.X + 20, INFO_CARD.Y + INFO_CARD.Height + 86, 15, INK);
	Footer("↑↓ / W S / 左スティック  選ぶ    ←→ / 十字キー  変える（変えた音で聞ける）    Backspace / ×  戻る");
}

void CodexMenu::DrawArmCosts(const SceneCalc& scene, const ARM_COST_TABLE& costs) const
{
	Header("腕の耐久の減る量", "OPTIONS / ARM DURABILITY");
	int selectedRow = -1, selectedItem = -1;
	ArmCostCalcUsedCell(scene.GetCursor(), selectedRow, selectedItem);
	const float cellLeft = COST_LEFT + COST_LABEL_WIDTH;
	Bar({ COST_LEFT - 60, 136, COST_ROW_WIDTH + 60, 34 }, 0.0f, INK, 0, 0);
	for (int item = 0; item < ARM_COST_ITEM_COUNT; ++item) {
		Word(COST_COLUMNS[item], cellLeft + item * COST_CELL_WIDTH + 4, 144, 12, item == selectedItem ? LIME : WHITE);
	}
	// 行が多いときは、見せる行の数だけ描き、右にスクロールの位置を出す（行の間隔は変えない）。
	const int top = scene.GetCostScrollTop();
	const int shown = (std::min)(static_cast<int>(ARM_COST_ROW_COUNT), ARM_COST_VISIBLE_ROWS);
	for (int row = top; row < top + shown; ++row) {
		const float y = COST_TOP + (row - top) * COST_GAP;
		const bool rowSelected = row == selectedRow;
		Bar({ COST_LEFT - 60, y, COST_ROW_WIDTH + 60, COST_GAP - 8 }, 0.0f, rowSelected ? LIME : WHITE, 3, rowSelected ? 6.0f : 3.0f);
		Word(COST_ROWS[row], COST_LEFT, y + 10, 15, INK);
		for (int item = 0; item < ARM_COST_ITEM_COUNT; ++item) {
			const float x = cellLeft + item * COST_CELL_WIDTH;
			const bool selected = rowSelected && item == selectedItem;
			if (selected) Bar({ x, y + 4, COST_CELL_WIDTH - 10, COST_GAP - 16 }, SLANT, PURPLE, 0, 0);
			char value[16];
			if (ArmCostCalcIsUsed(row, item)) sprintf_s(value, "%d", costs.Values[row][item]);
			else sprintf_s(value, "-"); // 使わない欄（文字画像に「―」がないので半角）
			Word(value, x + 22, y + 8, 17, selected ? WHITE : ArmCostCalcIsUsed(row, item) ? INK : MUTED, TEXT2D_FONT_POP);
		}
	}
	ScrollBar(COST_LEFT + COST_ROW_WIDTH + 14, COST_TOP, shown * COST_GAP - 8, top, shown, ARM_COST_ROW_COUNT);
	const int back = ArmCostCalcUsedCount();
	Button("戻る", "", scene.GetCursor() == back, true, -40, COST_TOP + shown * COST_GAP + 2, 300, 44, POP_WIDTH);
	if (selectedRow >= 0) {
		char line1[64];
		sprintf_s(line1, "%s：%d（はじめは %d）", COST_COLUMNS[selectedItem], costs.Values[selectedRow][selectedItem],
			ArmCostCalcDefault().Values[selectedRow][selectedItem]);
		InfoCard(INFO_CARD, COST_ROWS[selectedRow], line1, COST_NOTES[selectedRow][0], COST_NOTES[selectedRow][1]);
	}
	else InfoCard(INFO_CARD, "表を閉じる", "変更した値は、そのまま保持されます。", "Enter / ○ でオプションへ戻ります。", "");
	Word("当たり：1人でも効いた　外れ：誰にも効かなかった", INFO_CARD.X + 10, INFO_CARD.Y + INFO_CARD.Height + 34, 15, INK);
	Word("耐久は 100。オンラインははじめの値を使います。", INFO_CARD.X + 10, INFO_CARD.Y + INFO_CARD.Height + 64, 15, INK);
	Footer("↑↓ / W S / 左スティック  選ぶ    ←→ / 十字キー  5 ずつ変える    Backspace / ×  戻る");
}

void CodexMenu::DrawLobby(const SceneCalc& scene, const VersusCalc& participants, const NetSession& net,
	const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters) const
{
	const bool online = net.IsOnline();
	Header("キャラをえらぶ", online ? "CHARACTER SELECT / ONLINE" : "CHARACTER SELECT");
	// 1P（オンラインはホスト）だけが、上下でルールの行・自分のカード・人のいない枠を選ぶ。
	const bool owner = !online || net.IsHost();
	const int focus = owner ? participants.GetLobbyFocus() : -2;
	const GAME_RULE rule = online ? net.GetRule() : scene.GetRule();
	const bool ruleFocused = focus == VERSUS_LOBBY_FOCUS_RULE;
	const float ruleJut = ruleFocused ? JUT_WIDTH * fabsf(sinf(GetSeconds() * JUT_SPEED)) : 0.0f;
	Bar({ 700 + ruleJut, 36, 530, 42 }, SLANT, ruleFocused ? LIME : WHITE, 4, ruleFocused ? 8.0f : 5.0f);
	Word(rule == GAME_RULE_GAME ? "ルール   <  通常対戦  >" : "ルール   <  自由対戦（腕を選べる）  >",
		730 + ruleJut, 44, 17, INK, TEXT2D_FONT_POP);
	// 入るたびに、正面から回る向きと逆へ PREVIEW_START_YAW だけ傾けた向きから回し始める。
	// 入った最初のフレームは Update がまだ画面の変化を知らないので、0 秒として描く。
	const float lobbySeconds = m_LastScene != SCENE_TITLE ? 0.0f
		: std::chrono::duration<float>(std::chrono::steady_clock::now() - m_LobbyStart).count();
	const float yaw = std::fmod(lobbySeconds, PREVIEW_TURN_SECONDS) * (2.0f * PI / PREVIEW_TURN_SECONDS) - PREVIEW_START_YAW;
	int joinedCount = 0;
	int readyCount = 0;
	for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
		const float x = LOBBY_CARD_LEFT + slot * (LOBBY_CARD_WIDTH + LOBBY_CARD_GAP);
		const bool joined = online ? (net.GetMask() & (1u << slot)) != 0 : participants.IsHuman(slot);
		const bool ready = online ? (net.GetReadyMask() & (1u << slot)) != 0 : participants.IsReady(slot);
		if (joined) ++joinedCount;
		if (joined && ready) ++readyCount;
		const XMFLOAT4 color = Fighter::GetPlayerColor(slot);
		const RECT2D card{ x, LOBBY_CARD_TOP, LOBBY_CARD_WIDTH, LOBBY_CARD_HEIGHT };
		// 選んでいるカードは黄緑の太いふち。参加した人の影はプレイヤーの色。
		if (focus == slot) Number2DDrawBox(Grow(card, 11), LIME);
		Bar(card, 0.0f, joined ? WHITE : XMFLOAT4{ 0.93f, 0.88f, 0.95f, 1.0f }, 5, 10, joined ? color : INK);
		Bar({ x + 8, LOBBY_CARD_TOP + 10, LOBBY_CARD_WIDTH - 30, 50 }, SLANT, joined ? color : MUTED, 0, 0);
		char label[32];
		sprintf_s(label, "%dP", slot + 1);
		Shout(label, x + 24, LOBBY_CARD_TOP + 14, 30, WHITE, 3, 0);
		const int device = participants.GetDevice(slot);
		const char* deviceName = !joined ? "" : online ? (slot == net.GetLocalSlot() ? "ONLINE / あなた" : "ONLINE")
			: device == ACTION_DEVICE_KEYBOARD ? "KEYBOARD" : "CONTROLLER";
		Word(deviceName, x + 90, LOBBY_CARD_TOP + 26, 13, WHITE);
		const RECT2D preview{ x + 17, LOBBY_CARD_TOP + 70, LOBBY_CARD_WIDTH - 34, 300 };
		if (!joined) {
			// オンラインの空き枠はダミーだけ（キャラは選べない）。オフラインは 1P がダミーと CPU・キャラを選ぶ。
			const int level = online ? VERSUS_CPU_NONE : participants.GetCpuLevel(slot);
			Word(CPU_LEVEL_NAMES[level], x + 90, LOBBY_CARD_TOP + 26, 13, level != VERSUS_CPU_NONE ? LIME : WHITE);
			if (online) {
				Word("ダミー", x + LOBBY_CARD_WIDTH * 0.5f, LOBBY_CARD_TOP + 200, 24, MUTED, TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER);
				continue;
			}
			DrawCharacterPreview(characters[slot], preview, yaw, PREVIEW_VIEW_HEIGHT, slot);
			Word(CHARACTER_DATA::Get(characters[slot]).Name, x + LOBBY_CARD_WIDTH * 0.5f, LOBBY_CARD_TOP + 382, 22, MUTED,
				TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER);
			if (focus == slot) Word("十字キー  ←→ キャラ   ↑↓ 強さ", x + 6, LOBBY_STATUS_Y, 15, INK);
			continue;
		}
		DrawCharacterPreview(characters[slot], preview, yaw, PREVIEW_VIEW_HEIGHT, slot);
		Word(CHARACTER_DATA::Get(characters[slot]).Name, x + LOBBY_CARD_WIDTH * 0.5f, LOBBY_CARD_TOP + 382, 22, INK,
			TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER);
		if (ready) {
			// 準備OK は、カードの下に傾けて押したはんこ。
			const MENU_TURN stamp{ x + LOBBY_CARD_WIDTH * 0.5f, LOBBY_STATUS_Y + 4, -6.0f * PI / 180.0f };
			Bar({ x + 40, LOBBY_STATUS_Y - 20, LOBBY_CARD_WIDTH - 80, 48 }, 0.0f, LIME, 4, 6, INK, stamp);
			Word("準備OK！", x + LOBBY_CARD_WIDTH * 0.5f, LOBBY_STATUS_Y - 12, 22, INK,
				TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER, stamp);
		}
		else Word("十字キー  ←→ キャラ   ○ 準備OK", x + 6, LOBBY_STATUS_Y, 15, INK);
	}
	// 全員が準備OKなら開始の帯を出す（オンラインはホストのほかに1人以上つながっていること）。
	const bool allReady = readyCount > 0 && readyCount == joinedCount && (!online || joinedCount > 1);
	if (allReady) {
		const float angle = -2.0f * PI / 180.0f;
		Band(640, LOBBY_BANNER_Y + 26, 56, angle, INK);
		Band(640, LOBBY_BANNER_Y + 26, 46, angle, LIME);
		Shout("READY TO FIGHT!", 300, LOBBY_BANNER_Y + 10, 26, WHITE, 3, 4, GLYPH_ALIGN_CENTER, { 640, LOBBY_BANNER_Y + 26, angle });
		Word(online ? "ホストが Enter / ○ で開始" : "1P が Enter / ○ で開始", 820, LOBBY_BANNER_Y + 16, 18, INK,
			TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER, { 640, LOBBY_BANNER_Y + 26, angle });
	}
	else {
		Word(online ? "全員が ○ で準備OKになると、ホストが始められます。" : "1P が準備OKにして、もう一度決定で始めます。",
			LOBBY_CARD_LEFT, LOBBY_BANNER_Y + 16, 16, INK);
		if (net.IsHost()) {
			// 相手に伝えるアドレスは、帯の右に1行で出す。
			const std::string ip = "HOST IP  " + net.GetAddresses();
			Bar({ 760, LOBBY_BANNER_Y + 8, 470, 36 }, SLANT, INK, 0, 0);
			Word(ip.c_str(), 784, LOBBY_BANNER_Y + 16, 15, LIME);
		}
	}
	Footer(online ? "左スティック / W S  ルール（ホスト）   十字キー / ←→  キャラ・ルール   Enter / ○  準備OK・ホストが開始   ×  戻る"
		: "左スティック / W A S D  選ぶ（1P）   十字キー / ←→  キャラ・ルール・CPU の強さ   Enter / ○  準備OK・開始   Backspace / ×  取り消し・戻る");
}

void CodexMenu::UpdatePodium(const SceneCalc& scene, const VersusCalc& participants,
	const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters, const ArmManager* arms)
{
	const PodiumCalc podium(participants, scene.GetPodiumFrame());
	for (int i = 0; i < podium.WinnerCount + podium.LoserCount; ++i) {
		const bool first = i < podium.WinnerCount;
		const int slot = first ? podium.Winners[i].Slot : podium.Losers[i - podium.WinnerCount].Slot;
		auto& pose = m_PodiumPoses[slot];
		const auto& model = m_PreviewModels[characters[slot]];
		if (scene.GetPodiumFrame() == 0) {
			for (int hand = 0; hand < 2; ++hand) m_PodiumArms[slot][hand] = arms[slot].GetPodiumArm(hand);
			if (model.IsLoaded()) model.Reset(pose);
		}
		SKINNED_REQUEST request{};
		float blend = 0.0f;
		if (!first) {
			request.Clip = SKINNED_CLIP::RunnerUp;
			request.ClipTime = podium.List * PODIUM_CLIP_SECONDS;
		}
		else if (podium.Cut == PODIUM_CUT_POSE) {
			// Maya の30fps、27フレームで止めて、最後の静止区間を保つ。
			request.Clip = SKINNED_CLIP::Victory;
			request.ClipTime = podium.Pose * PODIUM_CLIP_SECONDS;
		}
		else if (podium.SinceLand < 0.0f) request.Clip = SKINNED_CLIP::Fall;
		else if (podium.SinceLand < LAND_SECONDS) {
			request.Clip = SKINNED_CLIP::Land;
			request.ClipTime = podium.SinceLand;
		}
		else {
			request.Clip = SKINNED_CLIP::Idle;
			blend = 0.12f;
		}
		model.Update(pose, request, 1.0f / 60.0f, blend);
	}
}

static XMFLOAT4 Shade(const XMFLOAT4& color, float bright, float alpha = 1.0f)
{
	return { color.x * bright, color.y * bright, color.z * bright, alpha };
}

// 紙吹雪。試合の乱数は使わない。
static void Confetti(float seconds)
{
	const XMFLOAT4 colors[] = { LIME, PINK, { 0.25f, 0.94f, 1, 1 }, { 1, 0.74f, 0.15f, 1 }, WHITE };
	for (int group = 0; group < 5; ++group) {
		QUAD2D bits[23];
		for (int i = 0; i < 23; ++i) {
			const int id = 23 * group + i;
			const float x = (id * 263 % 1280) + 30 * sinf(seconds * 1.7f + id);
			const float y = fmodf(73.0f * id + seconds * (150 + id % 90), 760.0f) - 40;
			const float w = 3 + 7 * fabsf(cosf(id + seconds * 4));
			bits[i] = QuadCalcRotate(QuadCalcRect({ x, y, w, 16 }), x, y, seconds * 3 + id);
		}
		Number2DDrawQuads(bits, 23, colors[group]);
	}
}

// 中心から広がる放射線。勝者の色で画面を埋める。
static void Rays(float x, float y, float turn, const XMFLOAT4& color)
{
	QUAD2D rays[RAY_COUNT];
	for (int i = 0; i < RAY_COUNT; ++i) {
		const float angle = turn + 2.0f * PI * i / RAY_COUNT;
		const float half = PI / RAY_COUNT * 0.5f;
		const float ax = x + cosf(angle - half) * 1500.0f, ay = y + sinf(angle - half) * 1500.0f;
		const float bx = x + cosf(angle + half) * 1500.0f, by = y + sinf(angle + half) * 1500.0f;
		rays[i] = { { x, ax, x, bx }, { y, ay, y, by } };
	}
	Number2DDrawQuads(rays, RAY_COUNT, color);
}

// 結果の背景：寄りの間は暗いマップ、決めポーズからは勝者の色の放射線（引き分けは人数分の斜めのコマ）。
static void WinnerBackground(const PodiumCalc& podium, float seconds, bool calm)
{
	Number2DDrawBox({ 0, 0, 1280, 720 }, INK);
	const bool tie = podium.WinnerCount > 1;
	const XMFLOAT4 color = Fighter::GetPlayerColor(podium.Winners[0].Slot);
	const float turn = calm ? 0.0f : seconds * RAY_SPEED;
	if (!tie && podium.Cut != PODIUM_CUT_POSE) {
		BackdropDraw({ 0.55f, 0.5f, 0.62f, 1 }, true);
		Number2DDrawBox({ 0, 0, 1280, 720 }, Shade(color, 0.25f, 0.45f));
		return;
	}
	if (!tie) {
		const float x = 640.0f + podium.Winners[0].Screen * 640.0f;
		Number2DDrawBox({ 0, 0, 1280, 720 }, Shade(color, 0.38f));
		Rays(x, 400.0f, turn, Shade(color, 0.66f));
		// 人のまわりだけ明るくして、放射線から浮かせる。
		Rays(x, 400.0f, -turn * 1.7f, { 1, 1, 1, 0.07f });
		return;
	}
	const float left = 640.0f + (podium.Winners[0].Screen - podium.Winners[1].Screen * 0.5f + podium.Winners[0].Screen * 0.5f) * 640.0f;
	const float width = (podium.Winners[1].Screen - podium.Winners[0].Screen) * 640.0f;
	for (int i = 0; i < podium.WinnerCount; ++i) {
		const XMFLOAT4 own = Fighter::GetPlayerColor(podium.Winners[i].Slot);
		// 両端のコマは、傾けても画面の端が空かないように外へ延ばす。
		const float from = i == 0 ? -400.0f : left + width * i;
		const float to = i == podium.WinnerCount - 1 ? 1700.0f : left + width * (i + 1);
		Number2DDrawQuad(QuadCalcSkew({ from, 0, to - from, 720 }, PANEL_LEAN), Shade(own, 0.5f));
		for (int k = 0; k < 5; ++k) {
			const float y = fmodf(k * 160.0f + (calm ? 0.0f : seconds * 220.0f), 800.0f) - 80.0f;
			Number2DDrawQuad(QuadCalcSkew({ from + PANEL_LEAN * (0.5f - (y + 20) / 720.0f), y, to - from, 40 }, PANEL_LEAN / 18.0f), Shade(own, 0.62f));
		}
	}
	for (int i = 1; i < podium.WinnerCount; ++i)
		Number2DDrawQuad(QuadCalcSkew({ left + width * i - 6, 0, 12, 720 }, PANEL_LEAN), INK);
}

// 着地した床：割れ目・飛び散る破片・広がる輪。
static void DrawLanding(const PodiumCalc& podium, const XMFLOAT4& color, float radius)
{
	ShapeDrawOctagonTop(radius, radius, radius * 0.6f, 0.0f, Shade(color, 0.3f));
	ShapeDrawOctagonTop(radius * 0.94f, radius * 0.94f, radius * 0.56f, 0.004f, { 0.17f, 0.12f, 0.25f, 1 });
	const float t = podium.SinceLand;
	if (t < 0.0f) return;
	const float grow = (std::min)(1.0f, t * 12.0f);
	for (int i = 0; i < CRACK_COUNT; ++i) {
		// 中心から2回折れる割れ目。長さと折れ方は番号で変える。
		float angle = 2.0f * PI * i / CRACK_COUNT + 0.3f * sinf(i * 7.0f);
		XMFLOAT3 from{ 0, 0.008f, 0 };
		for (int k = 0; k < 3; ++k) {
			const float length = radius * (0.2f + 0.08f * (i * 5 % 4)) * grow;
			const XMFLOAT3 to{ from.x + cosf(angle) * length, 0.008f, from.z + sinf(angle) * length };
			ShapeDrawBoxAlong(from, to, 0.06f - 0.018f * k, 0.004f, k == 0 ? Shade(color, 1.0f) : INK);
			from = to;
			angle += (i + k) % 2 ? 0.55f : -0.5f;
		}
	}
	for (int i = 0; i < DEBRIS_COUNT; ++i) {
		const float angle = 2.4f * i;
		const float speed = 1.2f + 0.25f * (i % 7);
		const float y = (2.6f + 0.3f * (i * 3 % 8)) * t - 0.5f * 9.8f * t * t;
		if (y < 0.0f) continue;
		const float size = 0.04f + 0.015f * (i % 5);
		const XMFLOAT3 p{ cosf(angle) * (0.3f + speed * t), y, sinf(angle) * (0.3f + speed * t) };
		const XMFLOAT3 end{ p.x + size * cosf(t * 11 + i), p.y + size * sinf(t * 9 + i), p.z + size * 0.4f };
		ShapeDrawBoxAlong(p, end, size, size, i % 3 ? XMFLOAT4{ 0.42f, 0.34f, 0.52f, 1 } : color);
	}
	const float ring = t / RING_SECONDS;
	if (ring < 1.0f) {
		const float r = radius * (0.2f + 1.3f * sqrtf(ring));
		const float width = radius * 0.16f * (1.0f - ring);
		XMFLOAT3 from{ r, 0.02f, 0 };
		for (int i = 1; i <= 32; ++i) {
			const float angle = 2.0f * PI * i / 32;
			const XMFLOAT3 to{ cosf(angle) * r, 0.02f, sinf(angle) * r };
			ShapeDrawBoxAlong(from, to, width, 0.012f, { 1, 1, 1, 0.75f * (1.0f - ring) });
			from = to;
		}
	}
}

void CodexMenu::DrawPodiumFighter(int slot, CHARACTER_TYPE character, const XMMATRIX& place, float bright) const
{
	const auto& data = CHARACTER_DATA::Get(character);
	const auto& model = m_PreviewModels[character];
	if (!model.IsLoaded()) return;
	const float scale = 1.8f * data.BodyScale / data.ModelHeight;
	const XMMATRIX world = XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(data.ModelYaw)
		* XMMatrixTranslation(0, -data.ModelFootY * scale, 0) * place;
	model.Draw(m_PodiumPoses[slot], world, Shade(Fighter::GetPlayerColor(slot), bright));
	for (int hand = 0; hand < 2; ++hand) {
		const Arm* arm = m_PodiumArms[slot][hand];
		if (!arm) continue;
		VEC3 shoulder, dir, tip;
		GetPodiumShoulder(slot, character, hand, place, shoulder, dir, tip);
		arm->DrawPodium(shoulder, dir, tip, (std::min)(data.ArmScale, PODIUM_ARM_SCALE));
	}
}

void CodexMenu::GetPodiumShoulder(int slot, CHARACTER_TYPE character, int hand, const XMMATRIX& place,
	VEC3& shoulder, VEC3& dir, VEC3& tip) const
{
	const auto& data = CHARACTER_DATA::Get(character);
	const auto& model = m_PreviewModels[character];
	const float scale = 1.8f * data.BodyScale / data.ModelHeight;
	const XMMATRIX world = XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(data.ModelYaw)
		* XMMatrixTranslation(0, -data.ModelFootY * scale, 0) * place;
	const float side = hand == 0 ? -1.0f : 1.0f;
	// 骨が取得できなかった場合だけ肩から斜め下に構える。
	XMVECTOR points[4] = { XMVectorSet(side * data.Shoulder.X, data.Shoulder.Y, data.Shoulder.Z, 1), {}, {}, {} };
	points[0] = XMVector3TransformCoord(points[0], place);
	points[2] = XMVectorAdd(points[0], XMVectorSet(side * 0.6f, -0.8f, 0, 0));
	points[3] = XMVectorAdd(points[2], XMVectorSet(side * 0.6f, -0.8f, 0, 0));
	float outward = 0.0f;
	const auto& chain = data.ArmChains[hand];
	if (chain[0]) {
		XMVECTOR bones[4];
		bool valid = true;
		for (int j = 0; j < 4 && valid; ++j) {
			ANIM_VEC3 p{};
			valid = model.GetNodePosition(m_PodiumPoses[slot], model.FindNode(chain[j]), p);
			bones[j] = XMVector3TransformCoord(XMVectorSet(p.X, p.Y, p.Z, 1), world);
		}
		if (valid) {
			for (int j = 0; j < 4; ++j) points[j] = bones[j];
			outward = side * data.ArmOutward;
		}
	}
	XMFLOAT3 s, d, t;
	XMStoreFloat3(&s, XMVectorAdd(points[0], XMVector3TransformNormal(XMVectorSet(outward, 0, 0, 0), place)));
	XMStoreFloat3(&d, XMVector3Normalize(XMVectorSubtract(points[2], points[0])));
	XMStoreFloat3(&t, XMVector3Normalize(XMVectorSubtract(points[3], points[2])));
	shoulder = { s.x, s.y, s.z };
	dir = { d.x, d.y, d.z };
	tip = { t.x, t.y, t.z };
}

void CodexMenu::DrawPodium(const SceneCalc& scene, const VersusCalc& participants,
	const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters) const
{
	const int frame = scene.GetPodiumFrame();
	const PodiumCalc podium(participants, frame);
	if (podium.WinnerCount == 0) return;
	const bool tie = podium.WinnerCount > 1;
	const bool posing = podium.Cut == PODIUM_CUT_POSE;
	const int winner = podium.Winners[0].Slot;
	const XMFLOAT4 color = Fighter::GetPlayerColor(winner);
	const float seconds = GetSeconds();
	WinnerBackground(podium, seconds, m_Calm);

	// 巨大な文字は人の後ろに置く。大きい状態から一気に縮めて叩きつけ、一覧へ移るときに上へ抜く。
	if (podium.Text > 0.0f && podium.List < 1.0f) {
		const char* text = tie ? "引き分け！" : "WINNER!";
		const float width = 1210.0f * (1.0f + 1.6f * (1.0f - podium.Text));
		const float height = width / TextWidth(text, 1.0f, TEXT2D_FONT_POP);
		const float y = (tie ? 130.0f : 190.0f) - height * TEXT_SCALE * 0.5f - podium.List * 520.0f;
		Shout(text, 640, y, height, WHITE, 9, 14, GLYPH_ALIGN_CENTER, { 640, 190, -3.0f * PI / 180.0f });
	}

	// カット割り。カメラは勝者の足元を原点にして、正面（+Z）から見る。
	const float body = CHARACTER_DATA::Get(characters[winner]).BodyScale;
	XMVECTOR eye, target;
	float fov = 45.0f;
	float roll = 0.0f;
	const float t = podium.CutTime;
	switch (podium.Cut) {
	case PODIUM_CUT_ARM: {
		const int hand = m_PodiumArms[winner][1] ? 1 : 0;
		VEC3 shoulder, dir, tip;
		GetPodiumShoulder(winner, characters[winner], hand, XMMatrixIdentity(), shoulder, dir, tip);
		const float side = hand == 0 ? -1.0f : 1.0f;
		// 肩から手先へなめるように下ろす。
		const float along = 0.08f + 0.27f * t;
		target = XMVectorSet(shoulder.X + dir.X * along, shoulder.Y + dir.Y * along, shoulder.Z + dir.Z * along, 1);
		eye = XMVectorAdd(target, XMVectorSet(side * (1.15f - 0.15f * t), -0.3f + 0.1f * t, 0.5f, 0));
		break;
	}
	case PODIUM_CUT_FACE:
		target = XMVectorSet(0, 1.6f * body, 0, 1);
		eye = XMVectorSet(-0.45f + 0.25f * t, 1.5f * body, 1.45f - 0.3f * t, 1);
		break;
	case PODIUM_CUT_POSE: {
		// 遠くから一気に寄って止め、あとはゆっくり近づく。
		const float rush = (1.0f - podium.Pose) * (1.0f - podium.Pose);
		const float gap = tie ? 1.12f + 0.14f * (podium.WinnerCount - 2) : 1.0f;
		const float wide = gap + (tie ? 0.22f * podium.List : 0.0f);
		target = XMVectorSet(0, 1.2f * body, 0, 1);
		eye = XMVectorSet(0.45f * (1.0f - podium.List), 0.22f, (2.3f + 2.4f * rush - 0.12f * t) * body * wide, 1);
		fov = 58.0f;
		roll = tie ? 0.0f : POSE_ROLL * (1.0f - podium.List);
		break;
	}
	default: {
		const float wide = tie ? 1.0f + 0.1f * (podium.WinnerCount - 2) : 1.0f;
		target = XMVectorSet(0, 0.95f * body, 0, 1);
		eye = XMVectorSet(-0.6f + 0.5f * t, 0.75f, (4.6f - 0.6f * t) * wide, 1);
		break;
	}
	}
	const XMMATRIX view = XMMatrixLookAtLH(eye, target, XMVectorSet(0, 1, 0, 0)) * XMMatrixRotationZ(roll);
	const XMMATRIX projection = XMMatrixPerspectiveFovLH(XMConvertToRadians(fov), 16.0f / 9.0f, 0.1f, 40.0f);
	const float shake = podium.Shake * SHAKE_SIZE * (m_Calm ? 0.2f : 1.0f);
	const float shakeX = shake * sinf(frame * 2.3f), shakeY = shake * cosf(frame * 3.1f);

	LIGHT light{};
	light.Enable = TRUE;
	light.Direction = { 0.5f, -0.9f, -0.8f, 0 };
	light.Diffuse = { 0.75f, 0.75f, 0.78f, 1 };
	light.Ambient = { 0.46f, 0.43f, 0.5f, 1 };
	SetDepthEnable(true);
	Shader_SetViewMatrix(view);
	Shader_SetLight(light);
	// 負けた人は、一覧へ移るときに右の奥から並ぶ。
	if (podium.List > 0.0f) {
		Shader_SetProjectionMatrix(projection);
		for (int i = 0; i < podium.LoserCount; ++i) {
			const int slot = podium.Losers[i].Slot;
			const float x = LOSER_X[i] - (1.0f - podium.List) * 6.0f;
			DrawPodiumFighter(slot, characters[slot], XMMatrixRotationY(x < -1.0f ? 0.35f : -0.1f) * XMMatrixTranslation(x, 0, LOSER_Z), 0.7f);
		}
	}
	for (int i = 0; i < podium.WinnerCount; ++i) {
		// 全員を同じカメラで描き、画面の上でだけ左右へずらす（端の人が歪まない）。
		const int slot = podium.Winners[i].Slot;
		Shader_SetProjectionMatrix(projection * XMMatrixTranslation(podium.Winners[i].Screen + shakeX, shakeY, 0));
		DrawLanding(podium, Fighter::GetPlayerColor(slot), tie ? 0.95f : 2.6f);
		DrawPodiumFighter(slot, characters[slot], XMMatrixTranslation(0, podium.Fall * FALL_HEIGHT, 0), 1.0f);
	}
	SetDepthEnable(false);
	light.Enable = FALSE;
	Shader_SetLight(light);
	Shader_Begin();
	Shader_Set2DMatrix();

	if (podium.Text >= 1.0f) Confetti(seconds);
	// 誰が勝ったかを、足元の斜めの帯で見せる。
	const float show = podium.Text * (1.0f - podium.List);
	if (show > 0.0f) {
		for (int i = 0; i < podium.WinnerCount; ++i) {
			const int slot = podium.Winners[i].Slot;
			const float width = tie ? 1180.0f / podium.WinnerCount - 20.0f : 560.0f;
			const float x = tie ? 640.0f + podium.Winners[i].Screen * 640.0f - width * 0.5f : 50.0f - (1.0f - show) * 700.0f;
			const float y = tie ? 590.0f + (1.0f - show) * 200.0f : 560.0f;
			char label[16];
			sprintf_s(label, "%dP", slot + 1);
			Bar({ x, y, width, tie ? 70.0f : 96.0f }, SLANT, Fighter::GetPlayerColor(slot), 6, 8);
			Shout(label, x + 28, y + (tie ? 6 : 2), tie ? 42.0f : 66.0f, WHITE, 5, 4);
			Shout(CHARACTER_DATA::Get(characters[slot]).Name, x + width - 26, y + 16, tie ? 30.0f : 50.0f, WHITE, 4, 3, GLYPH_ALIGN_RIGHT);
		}
	}
	// 始まりは、勝者の色の斜めの帯が画面を切り裂いてから落ちてくる。
	if (frame < PodiumCalc::LAND_FRAME) {
		const float cut = frame / (float)PodiumCalc::FALL_FRAME;
		const float open = (std::max)(0.0f, cut - 1.0f);
		Number2DDrawBox({ 0, 0, 1280, 720 }, { INK.x, INK.y, INK.z, 1.0f - open });
		const float thick = 150.0f * (1.0f - open);
		const float length = 1700.0f * (std::min)(1.0f, cut);
		const float angle = -24.0f * PI / 180.0f;
		for (int i = 0; i < podium.WinnerCount; ++i) {
			const float y = 360.0f + (i - (podium.WinnerCount - 1) * 0.5f) * thick;
			const RECT2D rect{ -210.0f, y - thick * 0.5f, length, thick };
			Number2DDrawQuad(QuadCalcRotate(QuadCalcRect(Grow(rect, 10.0f * (1.0f - open))), 640, 360, angle), WHITE);
			Number2DDrawQuad(QuadCalcRotate(QuadCalcRect(rect), 640, 360, angle), Fighter::GetPlayerColor(podium.Winners[i].Slot));
		}
	}
	// 寄りのカットは上下を黒くして、映画のように見せる。
	if (!tie && !posing && podium.Cut != PODIUM_CUT_LAND) {
		Number2DDrawBox({ 0, 0, 1280, 84 }, INK);
		Number2DDrawBox({ 0, 636, 1280, 84 }, INK);
		Number2DDrawBox({ 0, 84, 1280, 5 }, color);
		Number2DDrawBox({ 0, 631, 1280, 5 }, color);
	}
	if (podium.Flash > 0.0f) Number2DDrawBox({ 0, 0, 1280, 720 }, { 1, 1, 1, podium.Flash * (m_Calm ? 0.12f : 0.6f) });
	if (scene.IsPodium()) Word("1P   Enter / ○  スキップ", 1240, 676, 17, WHITE, TEXT2D_FONT_BOLD, GLYPH_ALIGN_RIGHT);
}

void CodexMenu::DrawResult(const SceneCalc& scene, const VersusCalc& participants,
	const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters) const
{
	const int frame = scene.GetPodiumFrame();
	const PodiumCalc podium(participants, frame);
	if (podium.List <= 0.0f || podium.WinnerCount == 0) return;
	const int count = participants.GetHumanCount();
	const int winner = podium.Winners[0].Slot;
	char label[48];
	if (podium.WinnerCount > 1) sprintf_s(label, "引き分け！");
	else sprintf_s(label, participants.GetDevice(winner) == VERSUS_DEVICE_CPU ? "%dP（CPU）の勝ち！" : "%dP の勝ち！", winner + 1);
	Shout(label, 44.0f - (1.0f - podium.List) * 700.0f, 26, 58, LIME, 6, 7);
	// 順位は1行ずつ左から飛び込む。
	for (int order = 0; order < count; ++order) {
		const int slot = participants.GetRankedSlot(order);
		const int rank = participants.GetRank(slot);
		const bool first = rank == 1;
		const float x = RESULT_LEFT - (1.0f - PodiumCalc::CalcRow(frame, order)) * 700.0f;
		const float y = RESULT_TOP + order * RESULT_GAP;
		if (first) Bar({ x - 5, y - 5, RESULT_WIDTH + 10, RESULT_HEIGHT + 10 }, SLANT, LIME, 0, 0);
		Bar({ x, y, RESULT_WIDTH, RESULT_HEIGHT }, SLANT, INK, 3, 5);
		Bar({ x, y, 176, RESULT_HEIGHT }, SLANT, Fighter::GetPlayerColor(slot), 0, 0);
		sprintf_s(label, "%d位", rank);
		Shout(label, x + 18, y + 5, 36, first ? LIME : WHITE, 4, 3);
		sprintf_s(label, "%dP", slot + 1);
		Shout(label, x + 112, y + 12, 26, WHITE, 3, 2);
		Word(CHARACTER_DATA::Get(characters[slot]).Name, x + 194, y + 17, 20, WHITE);
		if (participants.GetDevice(slot) == VERSUS_DEVICE_CPU) Word("CPU", x + 330, y + 20, 15, LIME);
		Word("KO", x + RESULT_WIDTH - 104, y + 20, 18, WHITE, TEXT2D_FONT_POP);
		sprintf_s(label, "%d", participants.GetScore(slot));
		Word(label, x + RESULT_WIDTH - 18, y + 7, 34, LIME, TEXT2D_FONT_POP, GLYPH_ALIGN_RIGHT);
	}
	// 個人賞は、記録のあるものだけを順位の下に続ける。
	static constexpr const char* names[AWARD_COUNT] = { "最多撃破", "最長ふっとばし", "最多アーム取得" };
	int shown = 0;
	for (int a = 0; a < AWARD_COUNT; ++a) {
		char winners[32]{};
		int record = 0;
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const int value = participants.GetAward((MATCH_AWARD)a, slot);
			if (!value) continue;
			char player[8];
			sprintf_s(player, "%s%dP", record ? " " : "", slot + 1);
			strcat_s(winners, player);
			record = value;
		}
		if (!record) continue;
		const float x = RESULT_LEFT - (1.0f - PodiumCalc::CalcRow(frame, count + shown)) * 700.0f;
		const float y = RESULT_TOP + count * RESULT_GAP + 8 + shown * AWARD_GAP;
		Bar({ x, y, RESULT_WIDTH, AWARD_GAP - 8 }, SLANT, { INK.x, INK.y, INK.z, 0.88f }, 0, 0);
		Word(names[a], x + 18, y + 7, 18, LIME, TEXT2D_FONT_POP);
		Word(winners, x + 290, y + 7, 18, WHITE, TEXT2D_FONT_BOLD, GLYPH_ALIGN_CENTER);
		if (a == AWARD_DISTANCE) sprintf_s(label, "%d.%dm", record / 10, record % 10);
		else sprintf_s(label, "%d回", record);
		Word(label, x + RESULT_WIDTH - 18, y + 7, 18, LIME, TEXT2D_FONT_BOLD, GLYPH_ALIGN_RIGHT);
		++shown;
	}
	if (scene.IsPodium()) return;
	const float slide = (1.0f - podium.Overlay) * 420.0f;
	const char* items[] = { "もう一度", "キャラ選択へ", "メニューへ" };
	for (int i = 0; i < RESULT_ITEM_COUNT; ++i)
		Button(items[i], "", scene.GetCursor() == i, i == RESULT_ITEM_TITLE, 968 + slide, 498 + i * 55.0f,
			266, 44, 18);
	Footer("1P   ↑↓ / W S / 左スティック  選ぶ     Enter / ○  決定");
}

void CodexMenu::DrawMiniMap(STAGE_MAP map, const RECT2D& area) const
{
	// 上から見た図：北（+Z）が上。床のない所は濃い色のまま残す。
	static constexpr XMFLOAT4 VOID_COLOR{ 0.16f, 0.20f, 0.30f, 1.0f };
	// 試合の景観（game/stage.cpp）と同じ色。
	static constexpr XMFLOAT4 SURFACE_COLORS[] = {
		{ 0.88f, 0.84f, 1.00f, 1.0f }, // 床（郵便局。市場は下で岸の色にする）
		{ 0.78f, 0.96f, 0.20f, 1.0f }, // 仕分け台
		{ 1.00f, 0.36f, 0.70f, 1.0f }, // 屋根
		{ 0.62f, 0.40f, 1.00f, 1.0f }, // 坂（市場は下でオレンジにする）
		{ 0.25f, 0.82f, 0.76f, 1.0f }, // 低い荷道
		{ 0.30f, 0.62f, 1.00f, 1.0f }, // 市電の屋根
		{ 1.00f, 0.42f, 0.30f, 1.0f }, // シャッターの橋
		{ 1.00f, 0.45f, 0.62f, 1.0f }, // 建物の基礎
	};
	static constexpr XMFLOAT4 SHORE_COLOR{ 0.24f, 0.56f, 0.46f, 1.0f };
	static constexpr XMFLOAT4 MARKET_RAMP_COLOR{ 0.86f, 0.70f, 0.32f, 1.0f };
	// ネオンビル群とコロシアムは、景観のモデルの色に近づける。
	static constexpr XMFLOAT4 NEW_SURFACE_COLORS[] = {
		{ 0.30f, 0.27f, 0.45f, 1.0f }, // 車道
		{ 0.55f, 0.36f, 0.85f, 1.0f }, // 上に乗れる障害物（ビル・車など）
		{ 0.35f, 1.00f, 1.00f, 1.0f }, // ジャンプ台
		{ 0.96f, 0.86f, 0.66f, 1.0f }, // 倒れる柱
	};
	static constexpr XMFLOAT4 NEON_SIDEWALK_COLOR{ 0.62f, 0.55f, 0.75f, 1.0f };
	static constexpr XMFLOAT4 COLISEUM_FLOOR_COLOR{ 0.80f, 0.64f, 0.46f, 1.0f };
	static_assert(sizeof(SURFACE_COLORS) / sizeof(SURFACE_COLORS[0]) == STAGE_SURFACE_ROAD, "SURFACE_COLORS must cover the first surfaces");
	STAGE stage{};
	Number2DDrawBox(area, VOID_COLOR);
	if (!MapCalcBuild(map, 1.0f, stage)) return;
	const float scale = (std::min)(area.Width / (stage.HalfWidth * 2.0f), area.Height / (stage.HalfDepth * 2.0f)) * 0.92f;
	const float centerX = area.X + area.Width * 0.5f, centerY = area.Y + area.Height * 0.5f;
	const auto box = [&](float minX, float maxX, float minZ, float maxZ, const XMFLOAT4& color) {
		Number2DDrawBox({ centerX + minX * scale, centerY - maxZ * scale, (maxX - minX) * scale, (maxZ - minZ) * scale }, color);
	};
	// 区画は上から順に調べるので、下の行（基準の床）から描いて上の行を重ねる。
	// 区画のふち（回した区画・円・四隅を切った区画も）を多角形にし、1つ目の角からの三角形に分けて描く。
	for (int i = stage.RegionCount - 1; i >= 0; --i) {
		const STAGE_REGION& region = stage.Regions[i];
		XMFLOAT4 color = region.Surface < STAGE_SURFACE_ROAD ? SURFACE_COLORS[region.Surface] : NEW_SURFACE_COLORS[region.Surface - STAGE_SURFACE_ROAD];
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_FLOOR) color = SHORE_COLOR;
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_RAMP) {
			if (region.MaxZ <= -10.0f) color = region.MinX < 0.0f ? XMFLOAT4{ .71f,.76f,.80f,1 } : MARKET_RAMP_COLOR;
			else if (region.MinZ >= 10.0f) color = { .29f,.52f,.65f,1 };
			else color = { .94f,.89f,.76f,1 };
		}
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_LOW_ROAD) color = { 0.94f, 0.89f, 0.76f, 1.0f };
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_TRAM) color = { 0.29f, 0.52f, 0.65f, 1.0f };
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_SHUTTER) color = { 0.96f, 0.57f, 0.12f, 1.0f };
		if (map == STAGE_MAP_MARKET && region.Surface == STAGE_SURFACE_BASE) color = SHORE_COLOR;
		if (map == STAGE_MAP_NEON && region.Surface == STAGE_SURFACE_FLOOR) color = NEON_SIDEWALK_COLOR;
		if (map == STAGE_MAP_COLISEUM && region.Surface == STAGE_SURFACE_FLOOR) color = COLISEUM_FLOOR_COLOR;
		float corners[STAGE_OUTLINE_MAX][2];
		const int count = StageCalcRegionOutline(region, corners);
		QUAD2D triangles[STAGE_OUTLINE_MAX];
		int triangleCount = 0;
		for (int k = 1; k + 1 < count; ++k) {
			// 画面は北（+Z）が上。三角形を画面で時計回り（表）にそろえる（裏は描かれない）。
			float x[3], y[3];
			const int order[3] = { 0, k, k + 1 };
			for (int n = 0; n < 3; ++n) {
				x[n] = centerX + corners[order[n]][0] * scale;
				y[n] = centerY - corners[order[n]][1] * scale;
			}
			if ((x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0]) < 0.0f) { std::swap(x[1], x[2]); std::swap(y[1], y[2]); }
			triangles[triangleCount++] = { { x[0], x[1], x[2], x[2] }, { y[0], y[1], y[2], y[2] } };
		}
		Number2DDrawQuads(triangles, triangleCount, color);
	}
	if (map == STAGE_MAP_MARKET) {
		// 作業机の縮小図。開始位置やＧの目印はこの後で重ねる。
		static constexpr XMFLOAT4 paper{ .99f, .95f, .84f, 1.0f };
		static constexpr XMFLOAT4 navy{ .11f, .20f, .28f, 1.0f };
		static constexpr XMFLOAT4 paint[] = {
			{ .95f, .42f, .20f, 1 }, { .42f, .80f, .90f, 1 }, { .86f, .76f, .58f, 1 },
			{ .16f, .60f, .46f, 1 }, { .56f, .34f, .68f, 1 }, navy,
			{ .86f, .22f, .18f, 1 }, { .10f, .47f, .72f, 1 }, { 1, .72f, .12f, 1 }
		};
		box(-27, -21, 4, 10, paper);
		box(21, 27, -10, -4, navy);
		for (int j = 0; j < 3; ++j) {
			const float x = 1.85f * (j - 1);
			for (int i = 0; i < 3; ++i) {
				const float z = 7 + 1.85f * (1 - i);
				box(x - 24.71f, x - 23.29f, z - .71f, z + .71f, paint[i * 3 + j]);
			}
			box(x + 23.39f, x + 24.61f, -6.55f, -4.6f, j == 0 ? paint[8] : paper);
			box(x + 23.39f, x + 24.61f, -9.45f, -7.45f, j == 0 ? paper : paint[j == 1 ? 6 : 3]);
		}
		// 折り尺の目盛りと留め金、組立図の折り目、カッターの持ち手。
		box(-12, 12, 13, 14, paper);
		box(-12, 12, 10, 11, paper);
		for (int i = -11; i <= 11; ++i) box(i - .12f, i + .12f, 13.28f, 14, navy);
		for (float x : { -4.0f, 4.0f }) box(x - .46f, x + .46f, 11.54f, 12.46f, paint[8]);
		for (int i = -2; i < 2; ++i) {
			const float x = 8.0f * i;
			box(x + .42f, x + 7.58f, 2.40f, 3.66f, navy);
			box(x + 2.32f, x + 5.68f, -2.30f, 1.38f, { .55f, .66f, .73f, 1 });
			box(x + 2.76f, x + 5.24f, -1.86f, .94f, paper);
		}
		box(-4, 4, -11.62f, -10.5f, navy);
		box(-2, .35f, -12, -10.16f, paint[6]);
		box(4, 11.8f, -13.60f, -10.40f, navy);
		for (int i = 5; i < 12; ++i) box(i - .18f, i + .18f, -13.32f, -10.68f, { .4f, .5f, .52f, 1 });
	}
	// Ｇの始点（黄緑）と開始位置（プレイヤーの色）。
	const float dot = 7.0f;
	for (int i = 0; i < stage.LiftCount; ++i) {
		const STAGE_LIFT& lift = stage.Lifts[i];
		Number2DDrawBox({ centerX + lift.StartX * scale - dot * 0.5f, centerY - lift.StartZ * scale - dot * 0.5f, dot, dot }, INK);
		Number2DDrawBox({ centerX + lift.StartX * scale - dot * 0.35f, centerY - lift.StartZ * scale - dot * 0.35f, dot * 0.7f, dot * 0.7f }, LIME);
	}
	for (int i = 0; i < stage.SpawnCount; ++i) {
		const VEC3& spawn = stage.Spawns[i];
		Number2DDrawBox({ centerX + spawn.X * scale - dot * 0.6f, centerY - spawn.Z * scale - dot * 0.6f, dot * 1.2f, dot * 1.2f }, Fighter::GetPlayerColor(i));
	}
}

void CodexMenu::DrawMapSelect(const SceneCalc& scene, const NetSession& net, float sizeScale) const
{
	const bool online = net.IsOnline();
	const bool owner = !online || net.IsHost();
	Header("マップをえらぶ", online ? "STAGE SELECT / ONLINE" : "STAGE SELECT");
	// カードは MAP_CARDS_SHOWN 枚ずつ並べ、選んだマップがなるべく真ん中に来るように送る。
	const int first = (std::max)(0, (std::min)(static_cast<int>(scene.GetMap()) - 1, STAGE_MAP_COUNT - MAP_CARDS_SHOWN));
	for (int i = first; i < first + MAP_CARDS_SHOWN; ++i) {
		const bool selected = scene.GetMap() == i;
		const float x = MAP_CARD_LEFT + (i - first) * (MAP_CARD_WIDTH + MAP_CARD_GAP);
		// 選んだカードは黄緑の太いふちで、少し持ち上げる。
		const float top = MAP_CARD_TOP - (selected ? 10.0f * GetPop() : 0.0f);
		const RECT2D card{ x, top, MAP_CARD_WIDTH, MAP_CARD_HEIGHT };
		if (selected) Number2DDrawBox(Grow(card, 11), LIME);
		Bar(card, 0.0f, WHITE, 5, selected ? 12.0f : 8.0f, selected ? PINK : INK);
		Bar({ x + 8, top + 10, MAP_CARD_WIDTH - 30, 48 }, SLANT, selected ? PURPLE : MUTED, 0, 0);
		Word(MAP_NAMES[i], x + 26, top + 18, 24, WHITE, TEXT2D_FONT_POP);
		Word(MAP_SUBTITLES[i], x + 26, top + 66, 14, MUTED);
		DrawMiniMap(static_cast<STAGE_MAP>(i), { x + 16, top + 92, MAP_CARD_WIDTH - 32, MAP_PLAN_HEIGHT });
		for (int k = 0; k < 3; ++k) {
			Word(MAP_HELP[i][k], x + 22, top + 322 + k * 36.0f, 17, k == 0 ? INK : MUTED);
		}
	}
	// 左右にまだマップがあることを、カードの外の矢印で見せる。
	if (first > 0) Word("<", MAP_CARD_LEFT - 30, MAP_CARD_TOP + MAP_CARD_HEIGHT * 0.5f - 20, 34, PINK, TEXT2D_FONT_POP);
	if (first + MAP_CARDS_SHOWN < STAGE_MAP_COUNT) {
		Word(">", MAP_CARD_LEFT + MAP_CARDS_SHOWN * (MAP_CARD_WIDTH + MAP_CARD_GAP) - 8, MAP_CARD_TOP + MAP_CARD_HEIGHT * 0.5f - 20, 34, PINK, TEXT2D_FONT_POP);
	}
	char page[16];
	sprintf_s(page, "%d / %d", static_cast<int>(scene.GetMap()) + 1, static_cast<int>(STAGE_MAP_COUNT));
	Word(page, 1240, MAP_CARD_TOP - 34, 16, INK, TEXT2D_FONT_POP, GLYPH_ALIGN_RIGHT);
	char size[48];
	sprintf_s(size, "マップの広さ  ×%.2f（オプションで変更）", sizeScale);
	Word(size, MAP_CARD_LEFT, LOBBY_BANNER_Y + 2, 15, INK);
	const char* who = !owner ? "ホストがマップを選んでいます…" : online ? "ホストが Enter / ○ で決定" : "1P が Enter / ○ で決定";
	Bar({ 760, LOBBY_BANNER_Y + 4, 470, 42 }, SLANT, INK, 0, 0);
	Word(who, 995, LOBBY_BANNER_Y + 12, 18, LIME, TEXT2D_FONT_POP, GLYPH_ALIGN_CENTER);
	Footer(online ? "ホスト : 左スティック / A D  マップを選ぶ    Enter / ○  決定"
		: "1P : 左スティック / A D  マップを選ぶ    Enter / ○  決定    Backspace / ×  キャラ選択へ");
}

void CodexMenu::DrawPause(const SceneCalc& scene) const
{
	// 試合の画面を暗くして、斜めのピンクの帯の上にボタンを並べる。
	Number2DDrawBox({ 0, 0, 1280, 720 }, { INK.x, INK.y, INK.z, 0.55f });
	const float angle = -6.0f * PI / 180.0f;
	Band(640, 360, 330, angle, INK);
	Band(640, 360, 314, angle, { PINK.x, PINK.y, PINK.z, 0.92f });
	Shout("ポーズ", 120, 214, 64, WHITE, 6, 8, GLYPH_ALIGN_LEFT, { 220, 250, angle });
	Word("PAUSE", 134, 312, 20, LIME, TEXT2D_FONT_POP, GLYPH_ALIGN_LEFT, { 220, 250, angle });
	static constexpr const char* NAMES[PAUSE_ITEM_COUNT] = { "再開する", "ロビーに戻る", "タイトルに戻る" };
	static constexpr const char* SUBTITLES[PAUSE_ITEM_COUNT] = { "試合の続きから", "キャラ選択へ", "最初の画面へ" };
	for (int i = 0; i < PAUSE_ITEM_COUNT; ++i) {
		const char* name = scene.IsTutorial() && i == PAUSE_ITEM_LOBBY ? "練習を終了する" : NAMES[i];
		const char* subtitle = scene.IsTutorial() && i == PAUSE_ITEM_LOBBY ? "対戦方法の選択へ" : SUBTITLES[i];
		Button(name, subtitle, scene.GetCursor() == i, i == PAUSE_ITEM_TITLE, 560, 230 + i * 84.0f, 470, 66, POP_WIDTH);
	}
	Footer("↑↓ / W S / 左スティック  選ぶ    Enter / ○  決定    R / OPTIONS・Backspace / ×  試合に戻る");
}

void CodexMenu::Draw(const SceneCalc& scene, const VersusCalc& participants, const NetSession& net,
	const SessionAddressCalc& address, const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters,
	const MATCH_TUNING& tuning, const ARM_COST_TABLE& costs, bool optionsSaved, CONTROL_GUIDE controlGuide, int tutorialLimit) const
{
	if (scene.GetScene() != SCENE_RESULT) Background();
	switch (scene.GetScene()) {
	case SCENE_OPTIONS: DrawOptions(scene, tuning, optionsSaved, controlGuide, tutorialLimit); break;
	case SCENE_ARM_COSTS: DrawArmCosts(scene, costs); break;
	case SCENE_SOUND: DrawSound(scene); break;
	case SCENE_TITLE: DrawLobby(scene, participants, net, characters); break;
	case SCENE_RESULT:
		DrawPodium(scene, participants, characters);
		DrawResult(scene, participants, characters);
		break;
	case SCENE_GAME_START: DrawTitle(scene, characters); break;
	case SCENE_MODE_SELECT: DrawModeSelect(scene); break;
	case SCENE_JOIN_ADDRESS: DrawJoinAddress(address); break;
	case SCENE_MAP_SELECT: DrawMapSelect(scene, net, TuningCalcValue(tuning, TUNING_MAP_SIZE)); break;
	default: break;
	}
}

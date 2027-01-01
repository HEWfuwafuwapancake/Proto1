#include "game/visorhud.h"
#include "audio/se.h"
#include "core/gametime.h"
#include "core/shader.h"
#include "game/fightermanager.h"
#include "game/match.h"
#include "input/action.h"
#include "physics/scenecalc.h"
#include "physics/strongestcalc.h"
#include "physics/versuscalc.h"
#include "render/cubeflipcalc.h"
#include "render/number2d.h"
#include "render/quadcalc.h"
#include "render/text2d.h"
#include <cmath>
#include <fstream>
#include <sstream>


//------------------------------------------------------------------------------
//	調整用の値（位置・大きさは 1280×720 の座標のピクセル）
//------------------------------------------------------------------------------
static constexpr XMFLOAT4 WHITE{ 1.0f, 1.0f, 1.0f, 1.0f };
static constexpr XMFLOAT4 PLATE_COLOR{ 0.02f, 0.05f, 0.1f, 0.72f };	// 板・輪の中の色（暗い青の半透明）
static constexpr XMFLOAT4 SELECTED_COLOR{ 1.0f, 0.9f, 0.2f, 1.0f };	// DEBUG で選んでいる手の輪の色（メニューの選択と同じ黄色）

// 腕パネル（左手は左下、右手は右下。左右は鏡写し）
static constexpr float ARM_PANEL_MARGIN_X = 40.0f;	// 画面の横の端から、輪の外側まで
static constexpr float ARM_PANEL_MARGIN_Y = 34.0f;	// 画面の下の端から、輪の外側まで
static constexpr float ARM_RING_OUTER = 50.0f;		// 耐久の輪の外側の半径
static constexpr float ARM_RING_INNER = 42.0f;		// 耐久の輪の内側の半径
static constexpr int ARM_RING_SEGMENTS = 40;		// 輪を分ける数
static constexpr float ARM_ICON_SIZE = 70.0f;		// パネルのアイコンの大きさ
static constexpr float ARM_PLATE_LENGTH = 300.0f;	// 輪の中心から、名前の板の先までの長さ
static constexpr float ARM_PLATE_HEIGHT = 54.0f;	// 名前の板の高さ
static constexpr float ARM_PLATE_LEAN = 18.0f;		// 名前の板の傾き（上の辺が内側へずれる量）
static constexpr float ARM_PLATE_LINE = 3.0f;		// 名前の板の下の色の線の太さ
static constexpr float ARM_NAME_HEIGHT = 26.0f;		// 腕の名前の高さ
static constexpr float ARM_NAME_GAP = 12.0f;		// 輪の外側から名前まで
static constexpr float ARM_NAME_RISE = 25.0f;		// 輪の中心から名前の上端までの高さ（耐久の数字はその下）
static constexpr float ARM_NAME_TINT = 0.3f;		// 名前の白に腕の色を混ぜる割合
static constexpr const char* ARM_HAND_TEXTS[2] = { "左", "右" };	// どちらの手のボタンか（英語の L・R は読みにくいので日本語）
static constexpr float ARM_HAND_TEXT_HEIGHT = 26.0f;	// 「左」「右」の文字画像の高さ
static constexpr float ARM_HAND_BOX = 26.0f;		// 「左」「右」の四角の大きさ
static constexpr float ARM_USES_DIGIT_WIDTH = 8.0f;	// 耐久の数字の桁の幅（名前の下に出す）
static constexpr float ARM_USES_GAP = 5.0f;			// 名前の下端から耐久の数字まで
static constexpr float ARM_DURABILITY_MAX = 100.0f;
static constexpr float ARM_LOW_DURABILITY = 25.0f;	// これ以下で輪を赤く点滅させる
static constexpr float ARM_LOW_BLINK = 2.5f;		// 耐久わずかの点滅の回数（1秒あたり。光過敏に配慮して 3 回より少なくする）
static constexpr float ARM_LOW_CALM_MIX = 0.75f;	// 「光と揺れをおさえる」のとき、点滅させずに混ぜる赤の割合
static constexpr const char* ARM_LOW_TEXTS[2] = { "左の腕がこわれそう", "右の腕がこわれそう" };	// 耐久わずかの知らせ
static constexpr float ARM_LOW_WARNING_SECONDS = 1.6f;	// 知らせを出しておく秒数（最後の 0.3 秒で薄くする）
static constexpr float ARM_LOW_WARNING_Y = 0.5f;	// 知らせの基準の高さ（画面の高さに対する割合。0.5 で真ん中＝レティクルのあたり）
static constexpr float ARM_LOW_WARNING_OFFSET = 96.0f;	// 基準の高さから知らせの上端まで（下へ）
static constexpr float ARM_LOW_WARNING_HEIGHT = 28.0f;	// 知らせの文字画像の高さ
static constexpr float ARM_LOW_WARNING_LINE = 30.0f;	// 左右が同時に出たときの行の間隔
static constexpr XMFLOAT4 ARM_LOW_COLOR{ 1.0f, 0.2f, 0.15f, 1.0f };	// 耐久わずか・壊れたときの色
static constexpr float ARM_STRONGEST_PULSE = 2.0f;	// 最強アームの輪が明るくなる回数（1秒あたり）
static constexpr float ARM_BARE_ALPHA = 0.45f;		// 素手のときのパネルの濃さ
static constexpr float ARM_SELECTED_RADIUS = 56.0f;	// DEBUG で選んでいる手の、輪の外の黄色い輪の半径
static constexpr float ARM_FLIP_SECONDS = 0.2f;		// 名前を替える回転の秒数
static constexpr float ARM_EDGE_BRIGHTNESS = 0.65f;	// 回転中に横を向いた名前の明るさ

// 腕を拾った瞬間の演出（真ん中に大きく出してからパネルへ飛ばす）
static constexpr float EQUIP_POP_IN = 0.12f;		// 大きく出るまでの秒数
static constexpr float EQUIP_POP_HOLD = 0.45f;		// ここまで真ん中に止める（秒）
static constexpr float EQUIP_POP_SECONDS = 0.75f;	// パネルに着くまでの秒数
static constexpr float EQUIP_ARRIVE_SECONDS = 0.35f;	// 着いてからパネルが光る秒数
static constexpr float EQUIP_POP_SIZE = 150.0f;		// 真ん中に出すアイコンの大きさ
static constexpr float EQUIP_POP_OFFSET_X = 180.0f;	// 画面の真ん中から、手の側へずらす量
static constexpr float EQUIP_POP_Y = 0.34f;			// 出す高さ（画面の高さに対する割合）
static constexpr float EQUIP_POP_NAME = 44.0f;		// 真ん中に出す名前の高さ

// 腕が壊れた瞬間の演出
static constexpr float ARM_BREAK_SECONDS = 0.7f;	// 演出の秒数
static constexpr float ARM_BREAK_SHAKE = 7.0f;		// アイコンを震わせる幅
static constexpr int ARM_BREAK_SHARDS = 10;			// 飛ばす破片の数
static constexpr float ARM_BREAK_SPEED = 260.0f;	// 破片の速さ（ピクセル/秒）
static constexpr float ARM_BREAK_GRAVITY = 700.0f;	// 破片が落ちる速さの増え方
static constexpr float ARM_BREAK_SHARD_SIZE = 9.0f;	// 破片の大きさ
static constexpr const char* ARM_BREAK_TEXT = "こわれた！";	// 壊れたときにパネルの上に出す文字
static constexpr float ARM_BREAK_TEXT_HEIGHT = 26.0f;	// その文字画像の高さ
static constexpr float EQUIP_POP_BUSY_DIM = 0.35f;	// 真ん中に「たおした！+1」が出ている間の、拾った腕のアイコンの濃さ

// 大きな技の後隙（最強アームの長押し）のゲージ。アイコンの代わりに出す
static constexpr const char* RECOVERY_TEXT = "硬直！";	// 上の段の文字
static constexpr XMFLOAT4 RECOVERY_COLOR{ 1.0f, 0.42f, 0.1f, 1.0f };	// ゲージの色（使えないことを表すオレンジ）
static constexpr float RECOVERY_INNER = 38.0f;		// ゲージの内側の半径（外側は耐久の輪と同じ）
static constexpr float RECOVERY_TEXT_HEIGHT = 33.0f;	// 上の段の文字画像の高さ
static constexpr float RECOVERY_TEXT_RISE = 31.0f;	// 輪の中心から、上の段の上端まで
static constexpr float RECOVERY_DIGIT_WIDTH = 11.0f;	// 残りの秒の、数字の桁の幅（高さは2倍）
static constexpr float RECOVERY_DIGIT_DROP = 3.0f;	// 輪の中心から、数字の上端まで
static constexpr float RECOVERY_DOT = 4.0f;			// 小数点の大きさ
static constexpr float RECOVERY_DOT_GAP = 4.0f;		// 小数点と数字のすき間
static constexpr float TEXT_OUTLINE = 2.0f;			// 文字の縁取りの太さ

// バイザーの枠
static constexpr XMFLOAT4 VISOR_COLOR{ 0.35f, 0.85f, 1.0f, 0.6f };		// ふだんの枠の色（水色）
static constexpr XMFLOAT4 VISOR_DANGER_COLOR{ 1.0f, 0.25f, 0.2f, 0.75f };	// ダメージ % が高いときの枠の色（赤）
static constexpr float VISOR_DANGER_PERCENT = 150.0f;	// この % で枠が赤くなりきる
static constexpr float VISOR_INSET = 12.0f;			// 画面の端から、かぎまで
static constexpr float VISOR_CORNER_W = 130.0f;		// 四隅のかぎの横の長さ
static constexpr float VISOR_CORNER_H = 80.0f;		// 四隅のかぎの縦の長さ
static constexpr float VISOR_CHAMFER = 18.0f;		// かぎの角を斜めに切る大きさ
static constexpr float VISOR_LINE = 3.0f;			// かぎの線の太さ
static constexpr float VISOR_INNER_GAP = 8.0f;		// 内側の細いかぎまでのすき間
static constexpr float VISOR_INNER_LINE = 1.5f;		// 内側の細いかぎの太さ
static constexpr float VISOR_CLOCK_TOP_W = 250.0f;	// 時計の台の上の辺の幅
static constexpr float VISOR_CLOCK_BOTTOM_W = 190.0f;	// 時計の台の下の辺の幅
static constexpr float VISOR_CLOCK_H = 112.0f;		// 時計の台の高さ（Hud の残り秒数が収まる高さ）
static constexpr float VISOR_TICK_SPAN = 230.0f;	// 時計の台の横に並べる目盛りの幅（片側）
static constexpr float VISOR_TICK_STEP = 14.0f;		// 目盛りの間隔
static constexpr float VISOR_RAIL_HALF = 0.16f;		// 横の目盛りの長さの半分（画面の高さに対する割合）
static constexpr float VISOR_RAIL_STEP = 22.0f;		// 横の目盛りの間隔
static constexpr float VISOR_SHADE = 0.14f;			// 上下のふちを暗くする濃さ
static constexpr float VISOR_SHADE_SIZE = 34.0f;	// 上下のふちを暗くする幅
static constexpr float VISOR_PERCENT_TOP = 106.0f;	// 画面の下から、自分の % の台の上の辺まで（Hud の % が収まる高さ）
static constexpr float VISOR_PERCENT_W = 170.0f;	// 自分の % の台の下の辺の幅
static constexpr float VISOR_PERCENT_TOP_W = 120.0f;	// 自分の % の台の上の辺の幅
static constexpr float VISOR_HIT_JITTER = 5.0f;		// 当たって % が増えたとき、枠を揺らす幅
static constexpr float VISOR_HIT_SECONDS = 0.3f;	// 枠の揺れが消えるまでの秒数
static constexpr float VISOR_HIT_PER_PERCENT = 1.0f / 15.0f;	// 増えた % 1 あたりの揺れ（上限 1）

// 腕のチュートリアル映像（拾った手の名前の板の先と % の台のあいだ。左右は鏡写し。映像の中身は鏡にしない）
// 仕様は変わることがあるので、前の仕様も切り替えの値として残す（docs/plan/13_腕のチュートリアル映像.md の「6」）。
//
// 素材の組（assets/textures/tutorial/<組>/arm_<腕>.png・.txt。tools/film-arm-tutorial.ps1 -Set <組> で撮る）。見比べるときはここを替える。
//   "v1" … 最初の撮影（2026-12-13）。どの区間も1回分だけ撮った短い映像（くり返しの回数は .txt に書いていない）
//   "v2" … 追加ルール1で撮り直し。単発の単押しは「1秒続けて攻撃」を撮り、2回流す（.txt の tap_repeat 2）。カメラは v1 と同じ
//   "v3" … v2 と同じ撮り方で、カメラを近づけたもの（撮影の距離 ×0.8）
//   "v4" … v3 の撮り方（ナックルの長押しは離れた敵へ）で、develop の腕の調整（PR #329）のあとに撮り直したもの
static constexpr const char* TUTORIAL_SET = "v4";
// シートの名前（並びは ARM_TYPE と同じ。素手はない）
static constexpr const char* TUTORIAL_FILES[ARM_TYPE_COUNT] = {
	"arm_tentacle", "arm_hammer", "arm_knuckle", "arm_laser", "arm_katana", "arm_flail", "arm_spear", "arm_missile", "arm_strongest", nullptr,
};
// 短い区間のくり返し方
//   false … 最初の仕様：どの区間も1回だけ流す（.txt の回数も使わない）
//   true  … 追加ルール1（2026-12-13）：.txt に回数（tap_repeat・hold_repeat）があればその回数、なければ
//            TUTORIAL_MIN_SECONDS に届くまでくり返す。あいだに TUTORIAL_SEPARATOR_FRAMES コマの塗りつぶしを挟む
static constexpr bool TUTORIAL_REPEAT_SHORT = true;
static constexpr float TUTORIAL_MIN_SECONDS = 2.0f;	// 区間を少なくともこの秒数は見せる（くり返しのあいだも数える）
static constexpr int TUTORIAL_SEPARATOR_FRAMES = 2;	// くり返しのあいだに挟む塗りつぶしのコマの数
// 塗りつぶし（くり返しのあいだ・単押し → 長押しの切り替え）の色
//   TUTORIAL_FILL_DARK  … 明るい方のボタンの背景（ボタンの列の地）の黒に近い色。目を引きすぎない（2026-12-13 の指定）
//   TUTORIAL_FILL_WHITE … 明るい方のボタンの地の色（白）。最初にこう読んだ
//   TUTORIAL_FILL_THEME … 腕の色
enum TUTORIAL_FILL { TUTORIAL_FILL_DARK, TUTORIAL_FILL_WHITE, TUTORIAL_FILL_THEME };
static constexpr TUTORIAL_FILL TUTORIAL_FILL_COLOR = TUTORIAL_FILL_DARK;
// 出始めと、単押し → 長押しの切り替え（追加ルール3。2026-12-13）
//   TUTORIAL_WAIT_FOR_REVEAL   … true：マスクが開ききるまで1コマ目で止める／false：最初の仕様（マスク中も進める）
//   TUTORIAL_SWITCH_FRAMES     … 切り替えで挟む塗りつぶしのコマの数。塗りつぶしと長押しの1コマ目は下から上へ上書きして出す
//                                （ArmTutorialPlayer::SWITCH_WIPE_SECONDS）。0 なら最初の仕様（すぐ長押しへ）
//   TUTORIAL_HOLD_STILL_FRAMES … 切り替えのあと、長押しの1コマ目で止めるコマの数（0 なら止めない）
static constexpr bool TUTORIAL_WAIT_FOR_REVEAL = true;
static constexpr int TUTORIAL_SWITCH_FRAMES = 2;
static constexpr int TUTORIAL_HOLD_STILL_FRAMES = 1;
// くり返しのあいだの見せ方（2026-12-13）
//   false … 追加ルール1のまま：TUTORIAL_SEPARATOR_FRAMES コマの塗りつぶしだけ
//   true  … 単押し → 長押しの切り替えと同じ見せ方（塗りつぶしの上書き → 塗りつぶし → 1コマ目の上書き → 1コマ止める）。
//            どちらのくり返しか分かるよう、単押しは上から下へ、長押しは下から上へ上書きする
static constexpr bool TUTORIAL_REPEAT_LIKE_SWITCH = true;
// 切り替え・くり返しのあいだを黒くするか（2026-12-13）
//   true  … 黒の塗りつぶしと上書き（上の TUTORIAL_SWITCH_FRAMES・TUTORIAL_REPEAT_LIKE_SWITCH の見せ方）
//   false … 黒くしない。単押し → 長押しは同じ長さ（塗りつぶし＋上書き）のクロスフェードのあと1コマ目で止める。
//            くり返しのあいだは最後のコマと1コマ目で TUTORIAL_HOLD_STILL_FRAMES コマずつ止めるだけ
static constexpr bool TUTORIAL_SWITCH_FILL = false;
// 入力の絵（単押し・長押しのボタンの列）
//   false … 最初の仕様：半透明（TUTORIAL_BUTTON_ALPHA）。今の区間ではない方は薄くする
//   true  … 追加ルール2（2026-12-13）：背景も含めて不透明（腕パネルに重なっても見やすく）。今の区間ではない方は暗い色にする
static constexpr bool TUTORIAL_BUTTONS_OPAQUE = true;
static constexpr float TUTORIAL_VIDEO_W = 170.0f;	// 映像の幅（16:9）
static constexpr float TUTORIAL_VIDEO_H = 96.0f;	// 映像の高さ
static constexpr float TUTORIAL_BORDER = 6.0f;		// 映像の上の、腕の色の太い縁
static constexpr float TUTORIAL_GAP = 4.0f;			// 名前の板の先から映像まで
static constexpr float TUTORIAL_BUTTONS_W = 54.0f;	// ボタンの絵の列の幅（名前の板の先の内側に重ねる）
static constexpr float TUTORIAL_VIDEO_ALPHA = 0.85f;	// 映像の不透明度
static constexpr float TUTORIAL_BUTTON_ALPHA = 0.9f;	// ボタンの絵の不透明度
static constexpr float TUTORIAL_DIM = 0.3f;			// 今の区間ではないボタンの絵の明るさ
static constexpr float TUTORIAL_PRESS_SINK = 3.0f;	// 押したときにボタンが沈む量
static constexpr float TUTORIAL_LABEL_H = 16.0f;	// 「長押し」の文字の高さ
static constexpr float TUTORIAL_GAUGE_H = 3.0f;		// ためのゲージの太さ

// 練習用の写真カード。動画に合わせて、両方の技のうち実演中の行にマーカーを引く。
static constexpr float PRACTICE_HOLD_START = 3.5f;
static constexpr float PRACTICE_END = 8.0f;
static constexpr float PRACTICE_STICK_SECONDS = 0.22f;
static constexpr XMFLOAT4 PRACTICE_INK{ 0.16f, 0.09f, 0.29f, 1 };
static constexpr XMFLOAT4 PRACTICE_PAPER{ 1, 0.98f, 0.89f, 1 };
static constexpr XMFLOAT4 PRACTICE_TAPE{ 1, 0.74f, 0.16f, 0.96f };
static constexpr XMFLOAT4 PRACTICE_MARKERS[] = { { 0.77f, 1, 0.23f, 1 }, { 0.40f, 0.90f, 1, 1 } };
static constexpr const char* PRACTICE_MOVES[ARM_TYPE_NONE][2] = {
	{ "つかんで投げる", "回転攻撃" },
	{ "たたきつけ", "しびれる衝撃波" },
	{ "連打で３連パンチ", "突進パンチ" },
	{ "レーザー銃", "３秒ためて貫通砲" },
	{ "斬りつけ", "ワープして居合斬り" },
	{ "鉄球を振る", "鉄球を投げる" },
	{ "連打で３連突き", "跳んでもう一度押す" },
	{ "追尾ミサイル", "一斉発射" },
	{ "巨大パンチ", "飛び込みスマッシュ" }
};

// 2つの色を混ぜる（t = 0 で a、1 で b）。
static XMFLOAT4 MixColor(const XMFLOAT4& a, const XMFLOAT4& b, float t)
{
	return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t };
}

// 色の不透明度だけを掛ける。
static XMFLOAT4 FadeColor(const XMFLOAT4& color, float alpha)
{
	return { color.x, color.y, color.z, color.w * alpha };
}

// 腕のチュートリアル映像のボタンの絵の色。不透明なら暗い地の色へ混ぜて暗くし、半透明なら薄くする。
static constexpr XMFLOAT4 TUTORIAL_SOLID_COLOR{ 0.06f, 0.09f, 0.15f, 1.0f };	// 不透明にするときのボタンの列の地の色（PLATE_COLOR を不透明にした色）
static XMFLOAT4 TutorialTint(const XMFLOAT4& color, float bright, float alpha)
{
	if (TUTORIAL_BUTTONS_OPAQUE) return FadeColor(MixColor(TUTORIAL_SOLID_COLOR, color, bright), alpha);
	return FadeColor(color, alpha * bright);
}

// 輪の一部（from〜to は 0〜1。上から時計回り）を、曲げた四角を並べて描く。inner を 0 にすると塗った円になる。
static void DrawRingArc(float centerX, float centerY, float inner, float outer, float from, float to, int segments, const XMFLOAT4& color)
{
	static constexpr int MAX_SEGMENTS = 64;
	if (to <= from || color.w <= 0.0f || segments <= 0) return;
	if (segments > MAX_SEGMENTS) segments = MAX_SEGMENTS;
	QUAD2D quads[MAX_SEGMENTS];
	int count = 0;
	const int first = static_cast<int>(floorf(from * segments));
	const int last = static_cast<int>(ceilf(to * segments));
	for (int i = first; i < last && count < MAX_SEGMENTS; ++i) {
		const float a0 = XM_2PI * fmaxf(from, static_cast<float>(i) / segments);
		const float a1 = XM_2PI * fminf(to, static_cast<float>(i + 1) / segments);
		const float s0 = sinf(a0), c0 = cosf(a0), s1 = sinf(a1), c1 = cosf(a1);
		// 外側の2つの角を上の辺、内側を下の辺にすると、どの角度でも表向きになる。
		quads[count++] = { { centerX + s0 * outer, centerX + s1 * outer, centerX + s0 * inner, centerX + s1 * inner },
			{ centerY - c0 * outer, centerY - c1 * outer, centerY - c0 * inner, centerY - c1 * inner } };
	}
	Number2DDrawQuads(quads, count, color);
}

// 太さのある線を、表と裏の向きの2つの四角として足す（向きによってどちらかが表になる）。
static void AddLine(QUAD2D quads[], int& count, int capacity, float x0, float y0, float x1, float y1, float thickness)
{
	if (count + 2 > capacity) return;
	const float dx = x1 - x0, dy = y1 - y0;
	const float length = sqrtf(dx * dx + dy * dy);
	if (length <= 0.0f) return;
	const float nx = -dy / length * thickness * 0.5f, ny = dx / length * thickness * 0.5f;
	quads[count++] = { { x0 + nx, x1 + nx, x0 - nx, x1 - nx }, { y0 + ny, y1 + ny, y0 - ny, y1 - ny } };
	quads[count++] = { { x1 + nx, x0 + nx, x1 - nx, x0 - nx }, { y1 + ny, y0 + ny, y1 - ny, y0 - ny } };
}


void VisorHud::Initialize(const FighterManager& fighters, int slot, const ArmManager& arms, const Match& match, const SceneCalc& scene)
{
	m_Fighters = &fighters;
	m_Slot = slot;
	m_Arms = &arms;
	m_Match = &match;
	m_Scene = &scene;
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
		m_ArmNames[type] = Text2DCreate(ArmGetName(static_cast<ARM_TYPE>(type)), TEXT2D_FONT_POP);
		const char* icon = ArmGetIconFile(static_cast<ARM_TYPE>(type));
		m_ArmIcons[type] = icon != nullptr ? Text2DLoadImage(icon) : -1;
	}
	m_HoldLabel = Text2DCreate("長押し", TEXT2D_FONT_BOLD);
	LoadTutorialClips();
	Reset();
}

void VisorHud::LoadTutorialClips(void)
{
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
		m_TutorialSheets[type] = -1;
		if (TUTORIAL_FILES[type] == nullptr) continue;
		const std::string path = std::string("assets/textures/tutorial/") + TUTORIAL_SET + "/" + TUTORIAL_FILES[type];
		std::ifstream file(path + ".txt");
		if (!file) continue;
		std::stringstream text;
		text << file.rdbuf();
		ARM_TUTORIAL_CLIP& clip = m_TutorialClips[type];
		if (!ArmTutorialCalcParseClip(text.str(), clip)) continue;
		// くり返しの回数を決める（.txt に書いてあればその回数）。あいだの長さも見せる時間に数える（上書きは1コマ分と数える）。
		const int gapFrames = !(TUTORIAL_REPEAT_LIKE_SWITCH && TUTORIAL_SWITCH_FRAMES > 0) ? TUTORIAL_SEPARATOR_FRAMES
			: TUTORIAL_SWITCH_FILL ? TUTORIAL_SWITCH_FRAMES + TUTORIAL_HOLD_STILL_FRAMES + 1 : TUTORIAL_HOLD_STILL_FRAMES * 2;
		for (ARM_TUTORIAL_SECTION* section : { &clip.Tap, &clip.Hold }) {
			if (!TUTORIAL_REPEAT_SHORT) section->Repeat = 1;
			else if (section->Repeat == 0) section->Repeat = ArmTutorialCalcRepeatCount(section->Frames, clip.Fps, gapFrames, TUTORIAL_MIN_SECONDS);
		}
		clip.SeparatorFrames = TUTORIAL_REPEAT_SHORT ? TUTORIAL_SEPARATOR_FRAMES : 0;
		clip.WaitForReveal = TUTORIAL_WAIT_FOR_REVEAL;
		clip.SwitchFrames = TUTORIAL_SWITCH_FRAMES;
		clip.HoldStillFrames = TUTORIAL_HOLD_STILL_FRAMES;
		clip.RepeatLikeSwitch = TUTORIAL_REPEAT_LIKE_SWITCH;
		clip.SwitchFill = TUTORIAL_SWITCH_FILL;
		m_TutorialSheets[type] = Text2DLoadImage((path + ".png").c_str());
	}
}

void VisorHud::Reset(void)
{
	for (int hand = 0; hand < 2; ++hand) {
		const ARM_TYPE type = m_Arms->GetType(hand);
		m_ArmFlips[hand] = { type, type, ARM_FLIP_SECONDS, 1 };
		m_EquipPops[hand] = -1.0f;
		m_ArmBreaks[hand] = -1.0f;
		m_LastBreakCounts[hand] = m_Arms->GetBreakCount(hand);
	}
	m_LastPercent = m_Fighters->GetPercent(m_Slot);
	m_HitShake = 0.0f;
	for (int hand = 0; hand < 2; ++hand) {
		m_LastDurabilities[hand] = m_Arms->GetDurability(hand);
		m_LowWarnings[hand] = -1.0f;
	}
	ResetTutorial();
}

void VisorHud::ResetTutorial(void)
{
	for (int hand = 0; hand < 2; ++hand) {
		m_Tutorials[hand].Stop();
		// 試合の始めに持っている腕は拾ったのではないので流さない。
		m_TutorialTypes[hand] = m_Arms->GetType(hand);
		m_TutorialBreaks[hand] = m_Arms->GetBreakCount(hand);
	}
	m_TutorialRule.Reset();
	// キーボードとパッドを両方使う枠は、キーボードから始める。
	const int device = m_Fighters->GetFighter(m_Slot).GetDevice();
	m_ButtonDevice.Reset(device == VERSUS_DEVICE_COMBINED ? ACTION_DEVICE_KEYBOARD : device);
}

void VisorHud::SetTutorialLateLimit(int limit)
{
	m_TutorialLateLimit = limit < 0 ? 0 : (limit > ArmTutorialRule::LATE_LIMIT_MAX ? ArmTutorialRule::LATE_LIMIT_MAX : limit);
}

void VisorHud::Update(void)
{
	const float dt = GameTimeGetDeltaTime();
	const float percent = m_Fighters->GetPercent(m_Slot);
	if (percent > m_LastPercent + 0.01f) m_HitShake = fminf(1.0f, m_HitShake + (percent - m_LastPercent) * VISOR_HIT_PER_PERCENT + 0.3f);
	else m_HitShake = fmaxf(0.0f, m_HitShake - dt / VISOR_HIT_SECONDS);
	m_LastPercent = percent;

	for (int hand = 0; hand < 2; ++hand) {
		ARM_FLIP& flip = m_ArmFlips[hand];
		const ARM_TYPE type = m_Arms->GetType(hand);
		// 耐久切れで壊れた瞬間（復活で素手になったときは出さない）
		const int breaks = m_Arms->GetBreakCount(hand);
		if (breaks != m_LastBreakCounts[hand]) {
			m_BrokenTypes[hand] = flip.Current;
			m_ArmBreaks[hand] = 0.0f;
			m_LastBreakCounts[hand] = breaks;
		}
		else if (m_ArmBreaks[hand] >= 0.0f) {
			m_ArmBreaks[hand] += dt;
			if (m_ArmBreaks[hand] >= ARM_BREAK_SECONDS) m_ArmBreaks[hand] = -1.0f;
		}
		// 耐久がわずかになった瞬間（腕パネルは画面の隅なので、真ん中の近くにも少しの間知らせる）
		const int durability = type == flip.Current ? m_Arms->GetDurability(hand) : -1;
		if (durability >= 0 && durability <= ARM_LOW_DURABILITY && m_LastDurabilities[hand] > ARM_LOW_DURABILITY) m_LowWarnings[hand] = 0.0f;
		else if (durability < 0) m_LowWarnings[hand] = -1.0f;
		else if (m_LowWarnings[hand] >= 0.0f) {
			m_LowWarnings[hand] += dt;
			if (m_LowWarnings[hand] >= ARM_LOW_WARNING_SECONDS) m_LowWarnings[hand] = -1.0f;
		}
		m_LastDurabilities[hand] = durability;
		if (type != flip.Current) {
			// 途中でも、最後に装備していた腕から次の回転を始める。腕を拾ったら真ん中から飛ばす。
			flip = { flip.Current, type, 0.0f, m_Arms->GetChangeDirection(hand) };
			m_EquipPops[hand] = type != ARM_TYPE_NONE ? 0.0f : -1.0f;
		}
		else {
			flip.Elapsed = fminf(ARM_FLIP_SECONDS, flip.Elapsed + dt);
			if (m_EquipPops[hand] >= 0.0f) {
				m_EquipPops[hand] += dt;
				if (m_EquipPops[hand] >= EQUIP_POP_SECONDS + EQUIP_ARRIVE_SECONDS) m_EquipPops[hand] = -1.0f;
			}
		}
	}
	// 練習では専用のカードを出す。非表示の小窓の再生音も止めておく。
	if (!m_Scene->IsTutorial()) UpdateTutorial(dt);
}

// このフレームに、その機器のボタンかスティックの入力があったか。
static bool HasDeviceInput(int device)
{
	for (int action = 0; action < ACTION_COUNT; ++action) {
		if (ActionIsPress(device, static_cast<ACTION>(action))) return true;
	}
	const ACTION_AXIS move = ActionGetMove(device);
	return fabsf(move.X) + fabsf(move.Y) > 0.3f;
}

int VisorHud::GetActiveDevice(void) const
{
	const int device = m_Fighters->GetFighter(m_Slot).GetDevice();
	if (device != VERSUS_DEVICE_COMBINED) return device; // 1つの機器だけの枠は替わらない
	if (HasDeviceInput(ACTION_DEVICE_KEYBOARD)) return ACTION_DEVICE_KEYBOARD;
	return HasDeviceInput(0) ? 0 : -1;
}

void VisorHud::UpdateTutorial(float dt)
{
	static constexpr ACTION HAND_ACTIONS[2] = { ACTION_ARM_LEFT, ACTION_ARM_RIGHT };
	const Fighter& fighter = m_Fighters->GetFighter(m_Slot);
	// 映像の時間は、試合が進んでいる間だけ進める（ポーズ・時間切れの後は止める）。
	const bool playing = m_Scene->GetScene() == SCENE_MATCH && m_Match->IsPlaying();
	const float step = playing ? dt : 0.0f;
	const int remaining = m_Match->GetRemainingSeconds();
	const bool late = m_Scene->GetRule() == GAME_RULE_GAME && remaining <= StrongestCapsuleCalc::SPAWN_REMAINING_SECONDS;
	const bool finished = m_Match->GetState() == MATCH_STATE_FINISHED;
	if (playing) m_ButtonDevice.Step(step, GetActiveDevice());
	for (int hand = 0; hand < 2; ++hand) {
		ArmTutorialPlayer& player = m_Tutorials[hand];
		const ARM_TYPE type = m_Arms->GetType(hand);
		const int breaks = m_Arms->GetBreakCount(hand);
		// 見せている間にその手のボタンを押したら、この試合ではその腕を次から流さない（今のものは最後まで流す）。
		// 押した瞬間はヒットストップの間は取れないので、押している間で見る。
		const ARM_TUTORIAL_PHASE phase = player.GetPhase();
		const bool showing = phase == ARM_TUTORIAL_PHASE_TAP || phase == ARM_TUTORIAL_PHASE_HOLD || phase == ARM_TUTORIAL_PHASE_FADE;
		if (playing && showing && fighter.IsPress(HAND_ACTIONS[hand])) m_TutorialRule.RecordPressed(m_TutorialTypes[hand]);
		// 腕が替わった・壊れた・場外や復活待ち・時間切れなら、止めて消す。
		const bool changed = type != m_TutorialTypes[hand];
		if (changed || breaks != m_TutorialBreaks[hand] || !fighter.IsActive() || finished) player.Stop();
		m_TutorialBreaks[hand] = breaks;
		if (changed) {
			m_TutorialTypes[hand] = type;
			// 最強アームは両手に付くが、右手の側にだけ流す。終盤の回数の上限は最強アームには掛けない。
			const bool strongest = type == ARM_TYPE_STRONGEST;
			const bool ready = type != ARM_TYPE_NONE && m_TutorialSheets[type] >= 0 && !(strongest && hand == 0);
			if (ready && fighter.IsActive() && !finished && m_TutorialRule.CanStart(type, strongest, remaining, late, m_TutorialLateLimit)) {
				// 拾った瞬間の演出（真ん中から飛んでパネルが光る）が終わってから見せる。
				player.Start(m_TutorialClips[type], EQUIP_POP_SECONDS + EQUIP_ARRIVE_SECONDS);
				m_TutorialRule.RecordStart(type);
			}
		}
		player.Step(step);
		if (playing && phase != player.GetPhase() && SeIsListener(m_Slot)) {
			if (player.GetPhase() == ARM_TUTORIAL_PHASE_TAP) SePlay(SE_GUIDE_SHOW, 0.32f);
			if (player.GetPhase() == ARM_TUTORIAL_PHASE_HOLD) SePlay(SE_GUIDE_NEXT, 0.32f);
		}
	}
}

void VisorHud::SetViewSize(float width, float height)
{
	m_Scale = fminf(width / (float)SCREEN_WIDTH, height / (float)SCREEN_HEIGHT);
	m_Width = width / m_Scale;
	m_Height = height / m_Scale;
}

bool VisorHud::IsVisible(void) const
{
	return m_Scene->GetScene() == SCENE_MATCH || m_Scene->GetScene() == SCENE_PAUSE;
}

RECT2D VisorHud::GetClockRect(float width)
{
	return { (width - VISOR_CLOCK_TOP_W) * 0.5f, 0.0f, VISOR_CLOCK_TOP_W, VISOR_CLOCK_H };
}

XMFLOAT2 VisorHud::GetArmIconCenter(int hand) const
{
	const float x = hand == 0 ? ARM_PANEL_MARGIN_X + ARM_RING_OUTER : m_Width - ARM_PANEL_MARGIN_X - ARM_RING_OUTER;
	return { x, m_Height - ARM_PANEL_MARGIN_Y - ARM_RING_OUTER };
}

// バイザー越しに見ているような枠を出す（真ん中は空けて視界を狭くしない）。% が高いほど赤くなり、当たると揺れる。
void VisorHud::DrawBack(void) const
{
	if (!IsVisible()) return;
	Shader_Set2DSize(m_Width, m_Height);
	const float danger = fminf(1.0f, m_Fighters->GetPercent(m_Slot) / VISOR_DANGER_PERCENT);
	const XMFLOAT4 color = MixColor(VISOR_COLOR, VISOR_DANGER_COLOR, danger);
	const float now = GameTimeGetElapsed();
	const float shake = m_Calm ? 0.0f : m_HitShake; // 「光と揺れをおさえる」なら揺らさない
	const float jx = sinf(now * 90.0f) * VISOR_HIT_JITTER * shake;
	const float jy = cosf(now * 70.0f) * VISOR_HIT_JITTER * shake * 0.6f;
	const float w = m_Width, h = m_Height, cx = w * 0.5f;
	const XMFLOAT4 plateColor{ PLATE_COLOR.x, PLATE_COLOR.y, PLATE_COLOR.z, 0.45f };

	// 上下のふちを少し暗くする（太さの違う帯を重ねて、外ほど濃くする）。
	for (int layer = 0; layer < 2; ++layer) {
		const float size = VISOR_SHADE_SIZE * (layer == 0 ? 1.0f : 0.5f);
		const XMFLOAT4 shade{ 0.0f, 0.0f, 0.0f, VISOR_SHADE * 0.5f };
		Number2DDrawBox({ 0.0f, 0.0f, w, size }, shade);
		Number2DDrawBox({ 0.0f, h - size, w, size }, shade);
	}

	// 四隅のかぎ（角を斜めに切った太い線と、その内側の細い線）
	static constexpr int LINE_CAPACITY = 64;
	QUAD2D thick[LINE_CAPACITY], thin[LINE_CAPACITY];
	int thickCount = 0, thinCount = 0;
	for (int corner = 0; corner < 4; ++corner) {
		const float inX = corner % 2 == 0 ? 1.0f : -1.0f; // 画面の内側へ向かう向き
		const float inY = corner < 2 ? 1.0f : -1.0f;
		const float ox = (inX > 0.0f ? VISOR_INSET : w - VISOR_INSET) + jx;
		const float oy = (inY > 0.0f ? VISOR_INSET : h - VISOR_INSET) + jy;
		AddLine(thick, thickCount, LINE_CAPACITY, ox + inX * VISOR_CHAMFER, oy, ox + inX * VISOR_CORNER_W, oy, VISOR_LINE);
		AddLine(thick, thickCount, LINE_CAPACITY, ox, oy + inY * VISOR_CHAMFER, ox, oy + inY * VISOR_CORNER_H, VISOR_LINE);
		AddLine(thick, thickCount, LINE_CAPACITY, ox + inX * VISOR_CHAMFER, oy, ox, oy + inY * VISOR_CHAMFER, VISOR_LINE);
		const float ix = ox + inX * VISOR_INNER_GAP, iy = oy + inY * VISOR_INNER_GAP;
		AddLine(thin, thinCount, LINE_CAPACITY, ix + inX * VISOR_CHAMFER, iy, ix + inX * VISOR_CORNER_W * 0.55f, iy, VISOR_INNER_LINE);
		AddLine(thin, thinCount, LINE_CAPACITY, ix, iy + inY * VISOR_CHAMFER, ix, iy + inY * VISOR_CORNER_H * 0.55f, VISOR_INNER_LINE);
		AddLine(thin, thinCount, LINE_CAPACITY, ix + inX * VISOR_CHAMFER, iy, ix, iy + inY * VISOR_CHAMFER, VISOR_INNER_LINE);
	}

	// 上の真ん中の時計の台（下がすぼまった台形）
	const float clockBottom = VISOR_CLOCK_H + jy;
	const QUAD2D clock{ { cx - VISOR_CLOCK_TOP_W * 0.5f + jx, cx + VISOR_CLOCK_TOP_W * 0.5f + jx,
		cx - VISOR_CLOCK_BOTTOM_W * 0.5f + jx, cx + VISOR_CLOCK_BOTTOM_W * 0.5f + jx },
		{ jy, jy, clockBottom, clockBottom } };
	Number2DDrawQuad(clock, plateColor);
	AddLine(thick, thickCount, LINE_CAPACITY, clock.X[2], clockBottom, clock.X[3], clockBottom, VISOR_LINE);
	AddLine(thin, thinCount, LINE_CAPACITY, clock.X[0], jy, clock.X[2], clockBottom, VISOR_INNER_LINE);
	AddLine(thin, thinCount, LINE_CAPACITY, clock.X[1], jy, clock.X[3], clockBottom, VISOR_INNER_LINE);

	// 下の真ん中の自分の % の台（上がすぼまった台形。左右の腕パネルの間）
	const float percentTop = h - VISOR_PERCENT_TOP + jy;
	const float percentBottom = h - VISOR_INSET + jy;
	const QUAD2D percent{ { cx - VISOR_PERCENT_TOP_W * 0.5f + jx, cx + VISOR_PERCENT_TOP_W * 0.5f + jx,
		cx - VISOR_PERCENT_W * 0.5f + jx, cx + VISOR_PERCENT_W * 0.5f + jx },
		{ percentTop, percentTop, percentBottom, percentBottom } };
	Number2DDrawQuad(percent, plateColor);
	AddLine(thick, thickCount, LINE_CAPACITY, percent.X[0], percentTop, percent.X[1], percentTop, VISOR_LINE);
	AddLine(thin, thinCount, LINE_CAPACITY, percent.X[0], percentTop, percent.X[2], percentBottom, VISOR_INNER_LINE);
	AddLine(thin, thinCount, LINE_CAPACITY, percent.X[1], percentTop, percent.X[3], percentBottom, VISOR_INNER_LINE);
	Number2DDrawQuads(thick, thickCount, color);
	Number2DDrawQuads(thin, thinCount, FadeColor(color, 0.6f));

	// 目盛り（時計の台の左右と、画面の左右の真ん中）
	static constexpr int TICK_CAPACITY = 128;
	RECT2D ticks[TICK_CAPACITY];
	int tickCount = 0;
	const int topTicks = static_cast<int>(VISOR_TICK_SPAN / VISOR_TICK_STEP);
	for (int i = 0; i <= topTicks && tickCount + 2 <= TICK_CAPACITY; ++i) {
		const float offset = VISOR_CLOCK_TOP_W * 0.5f + 10.0f + i * VISOR_TICK_STEP;
		const float length = i % 4 == 0 ? 12.0f : 6.0f;
		ticks[tickCount++] = { cx - offset + jx, VISOR_INSET + jy, 2.0f, length };
		ticks[tickCount++] = { cx + offset - 2.0f + jx, VISOR_INSET + jy, 2.0f, length };
	}
	const float railHalf = h * VISOR_RAIL_HALF;
	ticks[tickCount++] = { VISOR_INSET + jx, h * 0.5f - railHalf + jy, 2.0f, railHalf * 2.0f };
	ticks[tickCount++] = { w - VISOR_INSET - 2.0f + jx, h * 0.5f - railHalf + jy, 2.0f, railHalf * 2.0f };
	const int railTicks = static_cast<int>(railHalf * 2.0f / VISOR_RAIL_STEP);
	for (int i = 0; i <= railTicks && tickCount + 2 <= TICK_CAPACITY; ++i) {
		const float y = h * 0.5f - railHalf + i * VISOR_RAIL_STEP + jy;
		const float length = i % 3 == 0 ? 14.0f : 7.0f;
		ticks[tickCount++] = { VISOR_INSET + jx, y, length, 2.0f };
		ticks[tickCount++] = { w - VISOR_INSET - length + jx, y, length, 2.0f };
	}
	Number2DDrawRects(ticks, tickCount, FadeColor(color, 0.7f));
	Shader_Set2DSize((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
}

void VisorHud::DrawFront(bool centerBusy) const
{
	if (!IsVisible()) return;
	Shader_Set2DSize(m_Width, m_Height);
	for (int hand = 0; hand < 2; ++hand) {
		DrawArmPanel(hand);
		DrawArmBreak(hand);
	}
	if (!m_Scene->IsTutorial()) for (int hand = 0; hand < 2; ++hand) DrawTutorial(hand);
	// 時間切れのおおいの上には、拾った瞬間の大きなアイコンは出さない。
	if (m_Match->GetState() != MATCH_STATE_FINISHED) {
		// 自分の撃破の文字が真ん中にある間は、そちらを先に読めるよう拾った腕を薄くする。
		for (int hand = 0; hand < 2; ++hand) DrawEquipPop(hand, centerBusy ? EQUIP_POP_BUSY_DIM : 1.0f);
		for (int hand = 0; hand < 2; ++hand) DrawLowWarning(hand);
	}
	Shader_Set2DSize((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
}

// 左手は左下、右手は右下に、腕の色の輪とアイコン、内側へ伸びる名前の板を出す。
void VisorHud::DrawArmPanel(int hand) const
{
	const ARM_FLIP& flip = m_ArmFlips[hand];
	const ARM_TYPE type = flip.Current;
	const bool bare = type == ARM_TYPE_NONE;
	const float side = hand == 0 ? 1.0f : -1.0f; // 名前の板を伸ばす向き（左手は右へ、右手は左へ）
	const XMFLOAT2 c = GetArmIconCenter(hand);
	const float alpha = bare ? ARM_BARE_ALPHA : 1.0f;
	const XMFLOAT4 theme = ARM_THEME_COLORS[type];
	const float now = GameTimeGetElapsed();
	const float pop = m_EquipPops[hand];
	const bool flying = pop >= 0.0f && pop < EQUIP_POP_SECONDS; // 真ん中から飛んでくる間はパネルのアイコンを出さない
	const float arrive = pop >= EQUIP_POP_SECONDS ? fmaxf(0.0f, 1.0f - (pop - EQUIP_POP_SECONDS) / EQUIP_ARRIVE_SECONDS) : 0.0f;

	// 名前の板（輪の後ろから手の内側へ伸びる平行四辺形）と、下の腕の色の線
	const float lean = ARM_PLATE_LEAN * side;
	const float plateLeft = side > 0.0f ? c.x : c.x - ARM_PLATE_LENGTH;
	const float plateTop = c.y - ARM_PLATE_HEIGHT * 0.5f;
	Number2DDrawQuad(QuadCalcSkew({ plateLeft, plateTop, ARM_PLATE_LENGTH, ARM_PLATE_HEIGHT }, lean),
		FadeColor(MixColor(PLATE_COLOR, { theme.x, theme.y, theme.z, PLATE_COLOR.w }, arrive * 0.5f), alpha));
	// 下の線は、板の下の辺と同じだけずらし、同じ傾きにする。
	const float lineShift = lean * (ARM_PLATE_LINE / (2.0f * ARM_PLATE_HEIGHT) - 0.5f);
	Number2DDrawQuad(QuadCalcSkew({ plateLeft + lineShift, plateTop + ARM_PLATE_HEIGHT - ARM_PLATE_LINE, ARM_PLATE_LENGTH, ARM_PLATE_LINE },
		lean * ARM_PLATE_LINE / ARM_PLATE_HEIGHT), FadeColor(theme, alpha));

	// 輪の中を暗く塗り、耐久の輪を出す（減った所は暗く、残りわずかなら赤く点滅。最強アームは金色で脈打つ）
	DrawRingArc(c.x, c.y, 0.0f, ARM_RING_INNER, 0.0f, 1.0f, ARM_RING_SEGMENTS, FadeColor(PLATE_COLOR, alpha));
	DrawRingArc(c.x, c.y, ARM_RING_INNER, ARM_RING_OUTER, 0.0f, 1.0f, ARM_RING_SEGMENTS,
		{ theme.x * 0.3f, theme.y * 0.3f, theme.z * 0.3f, 0.6f * alpha });
	const int remaining = m_Arms->GetDurability(hand);
	if (!bare) {
		XMFLOAT4 ring = theme;
		float fill = 1.0f;
		if (remaining >= 0) {
			fill = fminf(1.0f, remaining / ARM_DURABILITY_MAX);
			if (remaining <= ARM_LOW_DURABILITY) {
				ring = MixColor(theme, ARM_LOW_COLOR, m_Calm ? ARM_LOW_CALM_MIX : 0.5f + 0.5f * sinf(now * XM_2PI * ARM_LOW_BLINK));
			}
		}
		else if (type == ARM_TYPE_STRONGEST) {
			ring = MixColor(theme, WHITE, 0.35f + 0.35f * sinf(now * XM_2PI * ARM_STRONGEST_PULSE));
		}
		// 左手は右回り、右手は左回りに残りを描き、欠けが名前の板の側から始まるようにする。
		if (hand == 0) DrawRingArc(c.x, c.y, ARM_RING_INNER, ARM_RING_OUTER, 0.0f, fill, ARM_RING_SEGMENTS, ring);
		else DrawRingArc(c.x, c.y, ARM_RING_INNER, ARM_RING_OUTER, 1.0f - fill, 1.0f, ARM_RING_SEGMENTS, ring);
	}
	if (m_Arms->IsDebug() && m_Arms->GetSelectedHand() == hand) {
		DrawRingArc(c.x, c.y, ARM_SELECTED_RADIUS - 3.0f, ARM_SELECTED_RADIUS, 0.0f, 1.0f, ARM_RING_SEGMENTS, SELECTED_COLOR);
	}
	const bool recovering = type == ARM_TYPE_STRONGEST && m_Arms->GetRecovery().Rest > 0.0f;
	if (recovering) DrawRecovery(hand);
	else if (!bare && !flying) {
		Text2DDraw(m_ArmIcons[type], c.x, c.y - ARM_ICON_SIZE * 0.5f, ARM_ICON_SIZE, GLYPH_ALIGN_CENTER, MixColor(theme, WHITE, arrive * 0.6f));
	}
	if (arrive > 0.0f) {
		// 着いた瞬間に、輪の外へ光の輪を広げる。
		const float radius = ARM_RING_OUTER + (1.0f - arrive) * 26.0f;
		DrawRingArc(c.x, c.y, radius - 3.0f, radius, 0.0f, 1.0f, ARM_RING_SEGMENTS, FadeColor(theme, arrive));
	}

	// 輪の外側の上に「左」「右」（どちらの手のボタンか）
	const float boxX = c.x - side * ARM_RING_OUTER * 0.78f - ARM_HAND_BOX * 0.5f;
	const float boxY = c.y - ARM_RING_OUTER * 0.78f - ARM_HAND_BOX * 0.5f;
	Number2DDrawBox({ boxX, boxY, ARM_HAND_BOX, ARM_HAND_BOX }, FadeColor(bare ? WHITE : theme, 0.9f * alpha));
	Text2DDraw(Text2DCreate(ARM_HAND_TEXTS[hand], TEXT2D_FONT_BOLD), boxX + ARM_HAND_BOX * 0.5f, boxY + (ARM_HAND_BOX - ARM_HAND_TEXT_HEIGHT) * 0.5f,
		ARM_HAND_TEXT_HEIGHT, GLYPH_ALIGN_CENTER, { PLATE_COLOR.x, PLATE_COLOR.y, PLATE_COLOR.z, alpha });

	// 名前（替わったときは前の名前から立方体を回すように替える）と、その下に耐久の数
	const float textX = c.x + side * (ARM_RING_OUTER + ARM_NAME_GAP);
	const GLYPH_ALIGN align = hand == 0 ? GLYPH_ALIGN_LEFT : GLYPH_ALIGN_RIGHT;
	const float nameY = c.y - ARM_NAME_RISE;
	const CUBE_FLIP faces = CubeFlipCalc(flip.Elapsed / ARM_FLIP_SECONDS, ARM_NAME_HEIGHT, flip.Direction);
	const auto drawFace = [&](ARM_TYPE faceType, const CUBE_FLIP_FACE& face) {
		const float brightness = ARM_EDGE_BRIGHTNESS + (1.0f - ARM_EDGE_BRIGHTNESS) * face.Facing;
		const XMFLOAT4 name = MixColor(WHITE, ARM_THEME_COLORS[faceType], ARM_NAME_TINT);
		Text2DDraw(m_ArmNames[faceType], textX, nameY + face.Y, face.Height, align,
			{ name.x * brightness, name.y * brightness, name.z * brightness, faceType == ARM_TYPE_NONE ? ARM_BARE_ALPHA : 1.0f }, ARM_NAME_HEIGHT);
	};
	drawFace(flip.Previous, faces.Previous);
	drawFace(flip.Current, faces.Next);
	if (remaining >= 0 && !bare) {
		Number2DDrawNumber(remaining, 1, textX, nameY + ARM_NAME_HEIGHT + ARM_USES_GAP, ARM_USES_DIGIT_WIDTH, align,
			remaining <= ARM_LOW_DURABILITY ? ARM_LOW_COLOR : WHITE);
	}
}

// 拾った腕のアイコンを、画面の真ん中（手の側へ少しずらす）に大きく出し、名前を見せてからパネルへ飛ばす。
void VisorHud::DrawRecovery(int hand) const
{
	const ARM_RECOVERY recovery = m_Arms->GetRecovery();
	const XMFLOAT2 c = GetArmIconCenter(hand);
	// 使えない時間が減るにつれて、真上から時計回りに削れていく。
	DrawRingArc(c.x, c.y, 0.0f, ARM_RING_OUTER, 0.0f, 1.0f, ARM_RING_SEGMENTS, { 0.05f, 0.03f, 0.03f, 1.0f });
	DrawRingArc(c.x, c.y, RECOVERY_INNER, ARM_RING_OUTER, 1.0f - recovery.Rest / recovery.Total, 1.0f, ARM_RING_SEGMENTS, RECOVERY_COLOR);
	Text2DDraw(Text2DCreate(RECOVERY_TEXT, TEXT2D_FONT_BOLD), c.x, c.y - RECOVERY_TEXT_RISE, RECOVERY_TEXT_HEIGHT, GLYPH_ALIGN_CENTER, WHITE);
	// 残りの秒（0.1 秒きざみの切り上げ。終わるまで 0.0 にしない）
	const int tenths = static_cast<int>(ceilf(recovery.Rest * 10.0f - 0.001f));
	const float top = c.y + RECOVERY_DIGIT_DROP;
	const float gap = RECOVERY_DOT * 0.5f + RECOVERY_DOT_GAP;
	Number2DDrawNumber(tenths / 10, 1, c.x - gap, top, RECOVERY_DIGIT_WIDTH, GLYPH_ALIGN_RIGHT, WHITE);
	Number2DDrawBox({ c.x - RECOVERY_DOT * 0.5f, top + RECOVERY_DIGIT_WIDTH * 2.0f - RECOVERY_DOT, RECOVERY_DOT, RECOVERY_DOT }, WHITE);
	Number2DDrawNumber(tenths % 10, 1, c.x + gap, top, RECOVERY_DIGIT_WIDTH, GLYPH_ALIGN_LEFT, WHITE);
}

void VisorHud::DrawEquipPop(int hand, float dim) const
{
	const float t = m_EquipPops[hand];
	const ARM_TYPE type = m_ArmFlips[hand].Current;
	if (t < 0.0f || t >= EQUIP_POP_SECONDS || type == ARM_TYPE_NONE) return;
	const XMFLOAT4 theme = ARM_THEME_COLORS[type];
	const float startX = m_Width * 0.5f + (hand == 0 ? -EQUIP_POP_OFFSET_X : EQUIP_POP_OFFSET_X);
	const float startY = m_Height * EQUIP_POP_Y;
	const XMFLOAT2 end = GetArmIconCenter(hand);
	float x = startX, y = startY, size = EQUIP_POP_SIZE, alpha = dim, nameAlpha = dim;
	if (t < EQUIP_POP_IN) {
		const float k = t / EQUIP_POP_IN;
		size *= 1.6f - 0.6f * k;
		alpha = nameAlpha = k * dim;
	}
	else if (t > EQUIP_POP_HOLD) {
		// だんだん速く、パネルの輪へ吸い込まれるように動かす。
		float k = (t - EQUIP_POP_HOLD) / (EQUIP_POP_SECONDS - EQUIP_POP_HOLD);
		k *= k;
		x = startX + (end.x - startX) * k;
		y = startY + (end.y - startY) * k;
		size = EQUIP_POP_SIZE + (ARM_ICON_SIZE - EQUIP_POP_SIZE) * k;
		nameAlpha = fmaxf(0.0f, 1.0f - k * 4.0f) * dim;
	}
	if (t < EQUIP_POP_HOLD) {
		const float k = t / EQUIP_POP_HOLD;
		const float radius = EQUIP_POP_SIZE * (0.45f + 0.45f * k);
		DrawRingArc(startX, startY, radius - 4.0f, radius, 0.0f, 1.0f, 48, FadeColor(theme, 0.8f * (1.0f - k) * dim));
	}
	DrawRingArc(x, y, 0.0f, size * 0.62f, 0.0f, 1.0f, ARM_RING_SEGMENTS, FadeColor(PLATE_COLOR, alpha));
	DrawRingArc(x, y, size * 0.62f - 3.0f, size * 0.62f, 0.0f, 1.0f, ARM_RING_SEGMENTS, FadeColor(theme, alpha));
	Text2DDraw(m_ArmIcons[type], x, y - size * 0.5f, size, GLYPH_ALIGN_CENTER, FadeColor(theme, alpha));
	if (nameAlpha > 0.0f) {
		// 明るい床の上でも読めるよう、名前の後ろに暗い斜めの板を敷き、下に腕の色の線を引く。
		const float nameY = startY + EQUIP_POP_SIZE * 0.62f + 10.0f;
		const float nameW = Text2DGetAspect(m_ArmNames[type]) * EQUIP_POP_NAME + 40.0f;
		const RECT2D back{ startX - nameW * 0.5f, nameY - 4.0f, nameW, EQUIP_POP_NAME + 8.0f };
		Number2DDrawQuad(QuadCalcSkew(back, 14.0f), FadeColor(PLATE_COLOR, nameAlpha));
		Number2DDrawQuad(QuadCalcSkew({ back.X - 7.0f, back.Y + back.Height - 3.0f, back.Width, 3.0f }, 1.0f), FadeColor(theme, nameAlpha));
		const XMFLOAT4 name = MixColor(WHITE, theme, ARM_NAME_TINT);
		Text2DDraw(m_ArmNames[type], startX, nameY, EQUIP_POP_NAME, GLYPH_ALIGN_CENTER, FadeColor(name, nameAlpha));
	}
}

// 壊れた腕のアイコンをパネルの上で赤く震わせて消し、破片を飛ばす。
void VisorHud::DrawArmBreak(int hand) const
{
	const float t = m_ArmBreaks[hand];
	const ARM_TYPE type = m_BrokenTypes[hand];
	if (t < 0.0f || t >= ARM_BREAK_SECONDS || type == ARM_TYPE_NONE) return;
	const float k = t / ARM_BREAK_SECONDS;
	const XMFLOAT2 c = GetArmIconCenter(hand);
	const float shake = sinf(t * 90.0f) * ARM_BREAK_SHAKE * (1.0f - k);
	Text2DDraw(m_ArmIcons[type], c.x + shake, c.y - ARM_ICON_SIZE * 0.5f, ARM_ICON_SIZE, GLYPH_ALIGN_CENTER, FadeColor(ARM_LOW_COLOR, 1.0f - k));
	const float radius = ARM_RING_OUTER + 34.0f * k;
	DrawRingArc(c.x, c.y, radius - 3.0f, radius, 0.0f, 1.0f, ARM_RING_SEGMENTS, FadeColor(ARM_LOW_COLOR, 1.0f - k));
	QUAD2D shards[ARM_BREAK_SHARDS];
	for (int i = 0; i < ARM_BREAK_SHARDS; ++i) {
		const float angle = XM_2PI * i / ARM_BREAK_SHARDS + 0.4f;
		const float speed = ARM_BREAK_SPEED * (0.6f + 0.1f * ((i * 7) % 5));
		const float px = c.x + cosf(angle) * speed * t;
		const float py = c.y + sinf(angle) * speed * t + 0.5f * ARM_BREAK_GRAVITY * t * t;
		const float s = ARM_BREAK_SHARD_SIZE;
		shards[i] = QuadCalcRotate(QuadCalcRect({ px - s * 0.5f, py - s * 0.5f, s, s }), px, py, t * 12.0f + i);
	}
	Number2DDrawQuads(shards, ARM_BREAK_SHARDS, FadeColor(ARM_THEME_COLORS[type], 1.0f - k));
	Text2DDrawOutlined(Text2DCreate(ARM_BREAK_TEXT, TEXT2D_FONT_BOLD), c.x, c.y - ARM_RING_OUTER - 34.0f - ARM_BREAK_TEXT_HEIGHT * 0.5f - 20.0f * k,
		ARM_BREAK_TEXT_HEIGHT, GLYPH_ALIGN_CENTER, FadeColor(ARM_LOW_COLOR, 1.0f - k), TEXT_OUTLINE);
}

// 耐久がわずかになった瞬間、レティクルの下に「左の腕がこわれそう」を出し、最後に薄くして消す（左右が同時なら2行）。
void VisorHud::DrawLowWarning(int hand) const
{
	const float t = m_LowWarnings[hand];
	if (t < 0.0f) return;
	const float alpha = fminf(1.0f, (ARM_LOW_WARNING_SECONDS - t) / 0.3f);
	const float y = m_Height * ARM_LOW_WARNING_Y + ARM_LOW_WARNING_OFFSET + (hand == 1 && m_LowWarnings[0] >= 0.0f ? ARM_LOW_WARNING_LINE : 0.0f);
	Text2DDrawOutlined(Text2DCreate(ARM_LOW_TEXTS[hand], TEXT2D_FONT_BOLD), m_Width * 0.5f, y, ARM_LOW_WARNING_HEIGHT, GLYPH_ALIGN_CENTER,
		FadeColor(ARM_LOW_COLOR, alpha), TEXT_OUTLINE);
}

// 名前の板の先に、映像（上に腕の色の太い縁）と、板の端に重ねた単押し・長押しのボタンの絵を出す。
// 板と同じ傾きの平行四辺形にし、出るときは腕の側から % の側へマスクを開く。消えるときは薄くするだけ。
void VisorHud::DrawTutorial(int hand) const
{
	const ARM_TUTORIAL_VIEW view = m_Tutorials[hand].GetView();
	const ARM_TYPE type = m_TutorialTypes[hand];
	if (!view.Visible || type == ARM_TYPE_NONE || m_TutorialSheets[type] < 0) return;
	const ARM_TUTORIAL_CLIP& clip = m_TutorialClips[type];
	const XMFLOAT4 theme = ARM_THEME_COLORS[type];
	const float side = hand == 0 ? 1.0f : -1.0f;
	const XMFLOAT2 c = GetArmIconCenter(hand);
	const float slope = ARM_PLATE_LEAN / ARM_PLATE_HEIGHT * side; // 高さ1あたりに、上の辺が内側へずれる量
	const float top = c.y - ARM_PLATE_HEIGHT * 0.5f;
	const float height = TUTORIAL_BORDER + TUTORIAL_VIDEO_H;
	const float middle = top + height * 0.5f;
	// 名前の板の先の線が、この高さの真ん中で通る横の位置。ここから映像は外へ、ボタンの絵は内へ並べる。
	const float plateEnd = c.x + side * ARM_PLATE_LENGTH - slope * (middle - c.y);
	const float innerX = plateEnd - side * (TUTORIAL_BUTTONS_W + TUTORIAL_GAP); // 腕の側の端（真ん中の高さで）
	const float outerX = plateEnd + side * (TUTORIAL_GAP + TUTORIAL_VIDEO_W);   // % の側の端
	const float panelLeft = fminf(innerX, outerX);
	const float panelWidth = fabsf(outerX - innerX);
	// 腕の側から開いていくマスク（0〜1 の横の範囲）
	const float from = side > 0.0f ? 0.0f : 1.0f - view.Reveal;
	const float to = side > 0.0f ? view.Reveal : 1.0f;
	// panel の横の範囲 [x0, x1]（真ん中の高さで）と縦の範囲 [y, y + h] の、傾けた四角を、マスクで切って返す。
	const auto slice = [&](float x0, float x1, float y, float h, float& cutFrom, float& cutTo) {
		const float a = fmaxf(x0, panelLeft + panelWidth * from);
		const float b = fminf(x1, panelLeft + panelWidth * to);
		cutFrom = (a - x0) / (x1 - x0);
		cutTo = (b - x0) / (x1 - x0);
		const float shift = -slope * (y + h * 0.5f - middle);
		return QuadCalcSkew({ a + shift, y, fmaxf(0.0f, b - a), h }, slope * h);
	};
	float cutFrom = 0.0f, cutTo = 0.0f;
	if (to <= from) return;

	// 暗い台・上の太い縁・映像
	Number2DDrawQuad(slice(panelLeft, panelLeft + panelWidth, top, height, cutFrom, cutTo), FadeColor(PLATE_COLOR, view.Alpha));
	Number2DDrawQuad(slice(panelLeft, panelLeft + panelWidth, top, TUTORIAL_BORDER, cutFrom, cutTo), FadeColor(theme, view.Alpha));
	const float videoX0 = side > 0.0f ? plateEnd + TUTORIAL_GAP : outerX;
	const QUAD2D video = slice(videoX0, videoX0 + TUTORIAL_VIDEO_W, top + TUTORIAL_BORDER, TUTORIAL_VIDEO_H, cutFrom, cutTo);
	const XMFLOAT4 fill = FadeColor(TUTORIAL_FILL_COLOR == TUTORIAL_FILL_THEME ? theme : TUTORIAL_FILL_COLOR == TUTORIAL_FILL_WHITE ? WHITE : TUTORIAL_SOLID_COLOR,
		TUTORIAL_VIDEO_ALPHA * view.Alpha);
	// 映像の縦の範囲 [y0, y1]（上が 0・下が 1 の割合）に、塗りつぶしかシートのコマを描く。
	const auto drawVideo = [&](bool separator, int sheetFrame, float y0, float y1, float alpha = 1.0f) {
		float from = 0.0f, to = 0.0f;
		const float h = TUTORIAL_VIDEO_H * (y1 - y0);
		const QUAD2D quad = slice(videoX0, videoX0 + TUTORIAL_VIDEO_W, top + TUTORIAL_BORDER + TUTORIAL_VIDEO_H * y0, h, from, to);
		if (to <= from || h <= 0.0f) return;
		if (separator) {
			Number2DDrawQuad(quad, fill);
			return;
		}
		const int total = clip.Tap.Frames + clip.Hold.Frames;
		const int rows = (total + clip.Columns - 1) / clip.Columns;
		const float cellU = 1.0f / clip.Columns, cellV = 1.0f / rows;
		const float insetU = 0.5f / (clip.Columns * clip.FrameWidth), insetV = 0.5f / (rows * clip.FrameHeight); // となりのコマがにじまないよう半ピクセル内側
		const float u0 = (sheetFrame % clip.Columns) * cellU + insetU;
		const float v0 = (sheetFrame / clip.Columns) * cellV + insetV;
		const float du = cellU - insetU * 2.0f, dv = cellV - insetV * 2.0f;
		Text2DDrawQuadUV(m_TutorialSheets[type], quad, { 1.0f, 1.0f, 1.0f, TUTORIAL_VIDEO_ALPHA * view.Alpha * alpha },
			{ u0 + du * from, v0 + dv * y0, du * (to - from), dv * (y1 - y0) });
	};
	// 切り替え・くり返しのあいだは、上に重ねる方を下から上へ（単押しのくり返しは上から下へ）上書きしていく。
	// 半透明なので、下の絵は上書きされていない所だけに描く。
	const float wipe = fminf(1.0f, fmaxf(0.0f, view.Wipe));
	if (view.WipeFromTop) {
		drawVideo(view.Separator, view.SheetFrame, wipe, 1.0f);
		if (wipe > 0.0f) drawVideo(view.WipeSeparator, view.WipeSheetFrame, 0.0f, wipe);
	}
	else {
		drawVideo(view.Separator, view.SheetFrame, 0.0f, 1.0f - wipe);
		if (wipe > 0.0f) drawVideo(view.WipeSeparator, view.WipeSheetFrame, 1.0f - wipe, 1.0f);
	}
	// 黒くしない切り替えは、次のコマを少しずつ濃く重ねるクロスフェード。
	if (view.Blend > 0.0f) drawVideo(false, view.BlendSheetFrame, 0.0f, 1.0f, fminf(1.0f, view.Blend));

	// ボタンの絵（上が単押し、下が長押し。今の区間を明るく、もう一方を暗く）。マスクが列の真ん中を越えたら出す。
	const float buttonsCenter = plateEnd - side * (TUTORIAL_GAP + TUTORIAL_BUTTONS_W * 0.5f);
	if (fabsf(buttonsCenter - (side > 0.0f ? panelLeft : panelLeft + panelWidth)) > panelWidth * view.Reveal) return;
	if (TUTORIAL_BUTTONS_OPAQUE) {
		// ボタンの列の地を、腕パネルの上でも透けない色で塗り、上の縁も塗り直す。
		const float columnX0 = side > 0.0f ? innerX : plateEnd;
		const float columnX1 = side > 0.0f ? plateEnd : innerX;
		Number2DDrawQuad(slice(columnX0, columnX1, top, height, cutFrom, cutTo), FadeColor(TUTORIAL_SOLID_COLOR, view.Alpha));
		Number2DDrawQuad(slice(columnX0, columnX1, top, TUTORIAL_BORDER, cutFrom, cutTo), FadeColor(theme, view.Alpha));
	}
	const float cellH = height * 0.5f;
	const auto cellX = [&](float y) { return buttonsCenter - slope * (y - middle); };
	const float alpha = (TUTORIAL_BUTTONS_OPAQUE ? 1.0f : TUTORIAL_BUTTON_ALPHA) * view.Alpha;
	const float tapY = top + (TUTORIAL_BORDER + cellH) * 0.5f;
	const float tapBright = view.Hold ? TUTORIAL_DIM : 1.0f;
	DrawTutorialButton(hand, cellX(tapY), tapY, !view.Hold && view.Pressed, tapBright, alpha);
	const float labelY = top + height - TUTORIAL_LABEL_H - TUTORIAL_GAUGE_H - 4.0f;
	const float holdY = (top + cellH + labelY) * 0.5f;
	const float holdBright = view.Hold ? 1.0f : TUTORIAL_DIM;
	DrawTutorialButton(hand, cellX(holdY), holdY, view.Hold && view.Pressed, holdBright, alpha);
	const float holdAlpha = TUTORIAL_BUTTONS_OPAQUE ? alpha : alpha * holdBright;
	Text2DDraw(m_HoldLabel, cellX(labelY + TUTORIAL_LABEL_H * 0.5f), labelY, TUTORIAL_LABEL_H, GLYPH_ALIGN_CENTER, TutorialTint(WHITE, holdBright, alpha));
	// ためのゲージ（長押しの区間だけ。押している間に増える）
	if (view.Hold) {
		const float gaugeY = top + height - TUTORIAL_GAUGE_H - 3.0f;
		const float gaugeW = TUTORIAL_BUTTONS_W - 14.0f;
		const float gx = cellX(gaugeY) - gaugeW * 0.5f;
		Number2DDrawBox({ gx, gaugeY, gaugeW, TUTORIAL_GAUGE_H }, TUTORIAL_BUTTONS_OPAQUE
			? FadeColor(MixColor(TUTORIAL_SOLID_COLOR, WHITE, 0.25f), holdAlpha) : FadeColor(WHITE, 0.25f * holdAlpha));
		Number2DDrawBox({ gx, gaugeY, gaugeW * view.HoldCharge, TUTORIAL_GAUGE_H }, FadeColor(MixColor(theme, WHITE, 0.3f), holdAlpha));
	}
}

void VisorHud::DrawPracticeClip(ARM_TYPE type, float elapsed, bool keyboard) const
{
	if (type < 0 || type >= ARM_TYPE_NONE || elapsed < 0 || elapsed >= PRACTICE_END) return;
	const bool left = m_Arms->GetType(0) == type;
	const bool right = m_Arms->GetType(1) == type;
	if ((!left && !right) || !m_Fighters->GetFighter(m_Slot).IsActive()) return;
	const bool both = left && right;
	const bool hold = elapsed >= PRACTICE_HOLD_START;
	const XMFLOAT4 marker = PRACTICE_MARKERS[hold ? 1 : 0];
	const ARM_TUTORIAL_CLIP& clip = m_TutorialClips[type];
	const ARM_TUTORIAL_SECTION& section = hold ? clip.Hold : clip.Tap;
	const bool hasVideo = m_TutorialSheets[type] >= 0 && section.Frames > 0 && clip.Columns > 0 && clip.Fps > 0;
	const float time = hold ? elapsed - PRACTICE_HOLD_START : elapsed;
	const int frame = hasVideo ? static_cast<int>(time * clip.Fps) % section.Frames : 0;

	// 紙、フィルム、文字を同じ支点で傾け、貼る瞬間だけ小さく弾ませる。
	const float enter = fminf(elapsed / PRACTICE_STICK_SECONDS, 1.0f);
	const float alpha = fminf(1.0f, (PRACTICE_END - elapsed) / PRACTICE_STICK_SECONDS);
	const float scale = m_Calm ? 1.0f : 0.88f + 0.12f * enter + 0.065f * sinf(enter * XM_PI);
	const float angle = 0.024f + (m_Calm ? 0.0f : (enter - 1.0f) * 0.09f);
	const auto card = [&](const QUAD2D& shape) {
		QUAD2D q = QuadCalcRotate(shape, 160, 166, angle);
		for (int i = 0; i < 4; ++i) {
			q.X[i] = 1078 + (q.X[i] - 160) * scale;
			q.Y[i] = 349 + (q.Y[i] - 166) * scale;
		}
		return q;
	};
	const auto paper = [&](RECT2D rect, const XMFLOAT4& color, float lean = 0.0f) {
		Number2DDrawQuad(card(QuadCalcSkew(rect, lean)), FadeColor(color, alpha));
	};
	const auto print = [&](int id, float cx, float cy, float size, float maxWidth, const XMFLOAT4& color) {
		const float aspect = Text2DGetAspect(id);
		if (aspect <= 0) return;
		const float h = fminf(size, maxWidth / aspect);
		const float w = aspect * h;
		Text2DDrawQuad(id, card(QuadCalcRect({ cx - w * 0.5f, cy - h * 0.5f, w, h })), FadeColor(color, alpha));
	};
	paper({ 4, 6, 323, 335 }, { 0.08f, 0.03f, 0.17f, 0.42f });
	paper({ -3, -3, 326, 338 }, PRACTICE_INK);
	paper({ 0, 0, 320, 332 }, PRACTICE_PAPER);
	paper({ 0, 328, 320, 4 }, { 0.90f, 0.79f, 0.63f, 1 });
	// 黄色いマスキングテープの斜線をまとめて描く。
	const auto tape = [&](RECT2D rect, float lean) {
		return card(QuadCalcRotate(QuadCalcSkew(rect, lean), 160, 0, -0.078f));
	};
	Number2DDrawQuad(tape({ 104, -10, 112, 20 }, 0), FadeColor(PRACTICE_TAPE, alpha));
	QUAD2D stripes[7];
	for (int i = 0; i < 7; ++i) stripes[i] = tape({ 111 + i * 15.0f, -10, 7, 20 }, 12);
	Number2DDrawQuads(stripes, 7, FadeColor(WHITE, 0.4f * alpha));

	// 上段の腕名シールと入力キー。映像の押したコマに合わせてキーを沈める。
	paper({ 12, 16, 39, 38 }, PRACTICE_INK, 6);
	print(m_ArmIcons[type], 31, 35, 33, 33, ARM_THEME_COLORS[type]);
	print(m_ArmNames[type], 130, 35, 28, 145, PRACTICE_INK);
	bool pressed = false;
	for (int i = 0; i < section.PressCount; ++i)
		if (frame >= section.Press[i] && frame < section.Release[i]) pressed = true;
	const float sink = pressed && !m_Calm ? 3.0f : 0.0f;
	const char* key = keyboard ? (both ? "左右  J / K" : left ? "J / 左クリック" : "K / 右クリック")
		: (both ? "左右 L1 / R1" : left ? "左腕 L1" : "右腕 R1");
	paper({ 203, 17, 104, 36 }, PRACTICE_INK);
	paper({ 206, 20 + sink, 98, 27 }, marker);
	print(Text2DCreate(key, TEXT2D_FONT_BOLD), 255, 33 + sink, 21, 94, PRACTICE_INK);

	// 隣のコマが縁に映り込まないように、両端を半ピクセルだけ内側に取る。
	paper({ 9, 61, 302, 179 }, PRACTICE_INK);
	if (hasVideo) {
		const int cell = frame + (hold ? clip.Tap.Frames : 0);
		const int rows = (clip.Tap.Frames + clip.Hold.Frames + clip.Columns - 1) / clip.Columns;
		const float du = 1.0f / clip.Columns, dv = 1.0f / rows;
		const float padU = du * 0.5f / clip.FrameWidth, padV = dv * 0.5f / clip.FrameHeight;
		Text2DDrawQuadUV(m_TutorialSheets[type], card(QuadCalcRect({ 12, 64, 296, 166.5f })), FadeColor(WHITE, alpha),
			{ cell % clip.Columns * du + padU, cell / clip.Columns * dv + padV, du - 2 * padU, dv - 2 * padV });
	}
	else print(m_ArmIcons[type], 160, 148, 120, 160, ARM_THEME_COLORS[type]);
	const float duration = hold ? PRACTICE_END - PRACTICE_HOLD_START : PRACTICE_HOLD_START;
	paper({ 12, 233, 296 * time / duration, 5 }, marker);

	for (int i = 0; i < 2; ++i) {
		const float y = 264 + i * 40.0f;
		const bool active = i == (hold ? 1 : 0);
		if (active) {
			paper({ 13, y - 17, 294, 34 }, marker, 9);
			paper({ 10, y - 17, 6, 34 }, { 1, 0.22f, 0.42f, 1 }, 9);
		}
		const char* action = i == 0 ? "単押し" : "長押し→離す";
		print(Text2DCreate(action, TEXT2D_FONT_BOLD), 72, y, 21, 111, PRACTICE_INK);
		paper({ 131, y - 10, 2, 20 }, FadeColor(PRACTICE_INK, 0.40f));
		print(Text2DCreate(PRACTICE_MOVES[type][i], TEXT2D_FONT_POP), 217, y, 23, 158, PRACTICE_INK);
	}
}

// パッドは「L1」「R1」のボタン、キーボードはマウス（左手は左、右手は右のボタンを光らせる）。押すと沈んで腕の色になる。
// bright は今の区間なら 1、そうでなければ TUTORIAL_DIM（不透明のときは暗い色に、半透明のときは薄くする）。
void VisorHud::DrawTutorialButton(int hand, float x, float y, bool pressed, float bright, float alpha) const
{
	const XMFLOAT4 theme = ARM_THEME_COLORS[m_TutorialTypes[hand]];
	const XMFLOAT4 ink{ PLATE_COLOR.x, PLATE_COLOR.y, PLATE_COLOR.z, alpha };
	const float sink = pressed ? TUTORIAL_PRESS_SINK : 0.0f;
	if (m_ButtonDevice.GetDevice() == ACTION_DEVICE_KEYBOARD) {
		static constexpr float W = 26.0f, H = 28.0f, BUTTON_H = 13.0f, SPLIT = 2.0f;
		const float left = x - W * 0.5f, upper = y - H * 0.5f;
		const XMFLOAT4 body = TutorialTint(MixColor(TUTORIAL_SOLID_COLOR, WHITE, 0.55f), bright, alpha);
		Number2DDrawBox({ left, upper + BUTTON_H, W, H - BUTTON_H }, TUTORIAL_BUTTONS_OPAQUE ? body : FadeColor(WHITE, 0.55f * alpha * bright)); // 胴
		const float half = (W - SPLIT) * 0.5f;
		const float activeX = hand == 0 ? left : left + half + SPLIT;
		const float otherX = hand == 0 ? left + half + SPLIT : left;
		Number2DDrawBox({ otherX, upper, half, BUTTON_H - SPLIT }, TUTORIAL_BUTTONS_OPAQUE ? body : FadeColor(WHITE, 0.55f * alpha * bright));
		Number2DDrawBox({ activeX, upper + sink, half, BUTTON_H - SPLIT }, TutorialTint(pressed ? theme : WHITE, bright, alpha));
		return;
	}
	static constexpr float W = 34.0f, H = 20.0f, DOT = 2.0f, EDGE = TUTORIAL_PRESS_SINK;
	const float left = x - W * 0.5f, upper = y - H * 0.5f - EDGE * 0.5f;
	if (!pressed) Number2DDrawBox({ left, upper + EDGE, W, H }, TutorialTint(MixColor(theme, ink, 0.6f), bright, alpha)); // 押す前のボタンの厚み
	Number2DDrawBox({ left, upper + sink, W, H }, TutorialTint(pressed ? theme : WHITE, bright, alpha));
	Number2DDrawText(hand == 0 ? "L1" : "R1", x, upper + sink + (H - DOT * 7.0f) * 0.5f, DOT, GLYPH_ALIGN_CENTER,
		TUTORIAL_BUTTONS_OPAQUE ? FadeColor(TUTORIAL_SOLID_COLOR, alpha) : FadeColor(ink, bright));
}

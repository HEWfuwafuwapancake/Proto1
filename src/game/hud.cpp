#include "game/hud.h"
#include "core/dx11.h"
#include "core/gametime.h"
#include "core/shader.h"
#include "game/camera.h"
#include "render/damagecolorcalc.h"
#include "game/fightermanager.h"
#include "game/match.h"
#include "game/netsession.h"
#include "game/strongestcapsule.h"
#include "game/visorhud.h"
#include "input/action.h"
#include "physics/scenecalc.h"
#include "render/number2d.h"
#include "render/quadcalc.h"
#include "render/text2d.h"
#include <cfloat>
#include <cmath>
#include <cstdio>


//------------------------------------------------------------------------------
//	調整用の値（位置・大きさはピクセル。画面は SCREEN_WIDTH × SCREEN_HEIGHT）
//------------------------------------------------------------------------------
static constexpr XMFLOAT4 TEXT_COLOR = { 1.0f, 1.0f, 1.0f, 1.0f };		// 文字の色（白）
static constexpr XMFLOAT4 COVER_COLOR = { 0.0f, 0.0f, 0.0f, 0.6f };		// シーンのおおい（半透明の黒）

static constexpr float SECONDS_DIGIT_WIDTH = 40.0f;	// 残り秒数の桁の幅（高さはこの2倍）
static constexpr float SECONDS_Y = 20.0f;			// 残り秒数の上端（横は画面の真ん中）

// % と KO 数の弾み（plan/11 の 2-1b・2-3。描画だけ）
static constexpr float POP_SECONDS = 0.3f;		// 弾みが消えるまでの秒数
static constexpr float POP_BASE = 0.35f;		// % が少しでも増えたときの弾み
static constexpr float POP_PER_PERCENT = 1.0f / 15.0f;	// 増えた % 1 あたりに足す弾み（上限 1）
static constexpr float PERCENT_POP_SCALE = 0.45f;	// 弾み 1 で数字を大きくする割合
static constexpr float PERCENT_POP_JITTER = 4.0f;	// 弾み 1 で数字を左右に震わせる幅
static constexpr float SCORE_POP_SCALE = 0.8f;		// 弾み 1 で KO 数を大きくする割合
static constexpr XMFLOAT4 SCORE_POP_COLOR{ 1.0f, 0.9f, 0.25f, 1.0f };	// 弾んでいる間の KO 数の色
// 画面に重ねる白い光（plan/11 の 2-1・2-5。描画だけ）
static constexpr float EDGE_FLASH_SECONDS = 0.2f;	// 強い当たりの、ふちの光が消えるまでの秒数
static constexpr float FULL_FLASH_SECONDS = 0.25f;	// 全体の光が消えるまでの秒数（場外にした・された瞬間）
static constexpr float EDGE_FLASH_THICKNESS = 36.0f;	// ふちの光の太さ（外側の帯。内側にその半分の帯を重ねて、外ほど濃くする）
static constexpr float EDGE_FLASH_ALPHA = 0.55f;	// 強さ 1 のときの、ふちの光の濃さ
static constexpr float FULL_FLASH_ALPHA = 0.45f;	// 強さ 1 のときの、全体の光の濃さ
// 撃破時のフィニッシュ演出（No.272。描画だけ）
static constexpr float SPEED_LINES_SECONDS = 0.45f;	// 集中線が消えるまでの秒数
static constexpr int SPEED_LINE_COUNT = 40;			// 集中線の本数
static constexpr float SPEED_LINE_WIDTH = 14.0f;	// 集中線の、画面のふちでの太さ
static constexpr float SPEED_LINE_LENGTH = 0.42f;	// 強さ 1 での長さ（画面の真ん中からふちまでの長さに対する割合）
static constexpr float SPEED_LINE_ALPHA = 0.75f;	// 強さ 1 での濃さ
static constexpr KO_BANNER_PARAMS KO_BANNER = {
	0.15f,	// 大きく出てから縮むまでの秒数
	2.2f,	// 出た瞬間の大きさ
	0.7f,	// 真ん中で止まっている秒数
	0.35f,	// KO 数へ飛んでいく秒数
	0.35f,	// 飛び終わりの大きさ
};
static constexpr float KO_BANNER_DOT = 11.0f;		// 「KO!」のドットの大きさ（高さは 7 倍）
static constexpr float KO_BANNER_Y = 0.3f;			// 「KO!」の真ん中の高さ（画面の高さに対する割合）
static constexpr float KO_BANNER_PLUS_GAP = 0.6f;	// 「KO!」と「+1」の間（ドットの大きさに対する倍率の文字数）
static constexpr float KO_BANNER_TAG_WIDTH = 18.0f;	// 倒した相手の番号（「3P」）の桁の幅
static constexpr XMFLOAT4 KO_BANNER_COLOR{ 1.0f, 0.88f, 0.2f, 1.0f };	// 「KO!」「+1」の色（金色）
static constexpr float KO_NOTICE_SECONDS = 2.2f;	// ほかの人の撃破のお知らせを出しておく秒数
static constexpr float KO_NOTICE_FADE_SECONDS = 0.3f;	// お知らせが消えるときに薄くなる秒数
static constexpr float KO_NOTICE_DOT = 3.0f;		// お知らせの「KO」のドットの大きさ
static constexpr float KO_NOTICE_TAG_WIDTH = 10.0f;	// お知らせの番号の桁の幅
static constexpr float KO_NOTICE_GAP = 10.0f;		// 時計の下からお知らせまでの間
static constexpr float KO_NOTICE_LINE = 28.0f;		// お知らせを縦に並べる間隔
static constexpr float KO_NOTICE_WORD_GAP = 10.0f;	// 番号と「KO」の間
static constexpr float SCORE_DIGIT_WIDTH = 28.0f;	// 左上のスコアの桁の幅
static constexpr float SCORE_X = 36.0f;				// 左上のスコアの左端（バイザーの内側の細いかぎ（端から 20）から離す）
static constexpr float SCORE_Y = 68.0f;				// KOの文字の下に置く
static constexpr float HUD_LABEL_Y = 32.0f;			// 左上の「KO」・右上の「1P」の上端（バイザーの内側の細いかぎから離す）
static constexpr float SELF_PERCENT_WIDTH = 22.0f;
static constexpr float SELF_PERCENT_BOTTOM = 92.0f;	// 自分の % は下の真ん中（左右の腕パネルの間。腕パネルは game/visorhud）
static constexpr float PLAYER_TAG_WIDTH = 14.0f;
static constexpr float PLAYER_TAG_GAP = 4.0f;
static constexpr float PLAYER_TAG_LINE = 34.0f;
// 1位の王冠（残り CROWN_REMAINING_SECONDS 秒から、KO 数1以上でいちばん多い人。同点は全員。高さは横に並ぶ文字と同じ）
static constexpr const char* CROWN_IMAGE_FILE = "assets/textures/ui/crown256_white.png";	// 白い王冠（その人の色を掛ける）
static constexpr int CROWN_REMAINING_SECONDS = 30;	// この残り秒数から出す（No.246 の仕様。最強カプセルは残り60秒）
static constexpr float SELF_CROWN_MARGIN = 36.0f;	// 右上：画面の右端から王冠の右端まで（左上の SCORE_X とそろえる）
static constexpr float CROWN_TAG_GAP = 10.0f;		// 右上：「1P」と王冠の間（王冠が出ていないときも「1P」の位置は同じ）
// 相手の頭の上の表示（%・番号・王冠）は、画面の上の時計・KO 数・「1P」に近づいたら、その下へずらす
static constexpr float HEAD_LABEL_WIDTH = 106.0f;	// 重なりを調べる幅（% と番号・王冠が収まる幅）
static constexpr float HEAD_LABEL_GAP = 10.0f;		// 時計などの下端とのすき間
static constexpr float HEAD_LABEL_SLOPE = 2.0f;		// 時計などから横に 1 離れるごとに、ずらす量を減らす量

// 試合中の操作一覧（オプションの「操作の表示」。画面全体の右端の真ん中に1回だけ出す）
// キーを変えたら input/action.cpp の ACTION_KEYS・ACTION_PAD_BUTTONS と docs/team/05_操作一覧.md も手で合わせる。
static constexpr int CONTROL_GUIDE_LINE_COUNT = 7;
static constexpr const char* CONTROL_GUIDE_LINES[CONTROL_GUIDE_LINE_COUNT][3] = {	// { 行動, キーボード, パッド }
	{ "移動",			"W A S D",							"左スティック" },
	{ "カメラ",			"マウス・↑ ↓ ← →",					"右スティック" },
	{ "ジャンプ",		"Space",							"×" },
	{ "ダッシュ",		"C",								"○" },
	{ "左腕 / 右腕",	"J / K・クリック（長押しでため）",	"L1 / R1（長押しでため）" },
	{ "腕を替える",		"Q / E ＋ 数字（DEBUG）",			"十字キー（DEBUG）" },
	{ "メニュー",		"R",								"OPTIONS" },
};
static constexpr float CONTROL_GUIDE_TEXT = 13.0f;		// 文字の高さ
static constexpr float CONTROL_GUIDE_LINE = 20.0f;		// 行の間隔
static constexpr float CONTROL_GUIDE_WIDTH = 330.0f;	// 帯の幅
static constexpr float CONTROL_GUIDE_NAME_WIDTH = 100.0f;	// 行動の名前の列の幅
static constexpr float CONTROL_GUIDE_PADDING = 10.0f;	// 帯の内側の余白
static constexpr XMFLOAT4 CONTROL_GUIDE_COLOR{ 1.0f, 1.0f, 1.0f, 0.6f };		// 文字（白の不透明度 0.6）
static constexpr XMFLOAT4 CONTROL_GUIDE_BACKGROUND{ 0.0f, 0.0f, 0.0f, 0.25f };	// 下の帯（黒の不透明度 0.25）

// レティクル（ロックオン中は相手を囲むかぎ括弧。色でハード・ソフトを分ける。狙う相手がいなければ画面の真ん中の十字）
static constexpr XMFLOAT4 LOCK_RETICLE_COLOR{ 1.0f, 0.78f, 0.2f, 1.0f };	// ハードロックのかぎ括弧・文字の色（黄色）
static constexpr float LOCK_RETICLE_PADDING = 1.15f;	// 体の上下の幅に対する、かぎ括弧の高さの倍率
static constexpr float LOCK_RETICLE_ASPECT = 0.8f;		// かぎ括弧の幅 ÷ 高さ
static constexpr float LOCK_RETICLE_MIN_HALF = 16.0f;	// かぎ括弧の高さの半分の最小（遠い相手）
static constexpr float LOCK_RETICLE_MAX_HALF = 220.0f;	// かぎ括弧の高さの半分の最大（近い相手）
static constexpr float LOCK_RETICLE_CORNER = 0.35f;		// 角の線の長さ（幅・高さの半分のうち短い方に対する割合）
static constexpr float LOCK_RETICLE_THICKNESS = 3.0f;	// 角の線の太さ
static constexpr float LOCK_TEXT_DOT = 2.5f;			// かぎ括弧の下の距離（「11M」）のドットの大きさ
static constexpr float LOCK_TEXT_GAP = 6.0f;			// かぎ括弧の下端から文字までのすき間
static constexpr XMFLOAT4 SOFT_RETICLE_COLOR{ 0.35f, 1.0f, 0.45f, 1.0f };	// ソフトロックのかぎ括弧・文字の色（緑）
static constexpr XMFLOAT4 FREE_RETICLE_COLOR{ 0.2f, 0.9f, 1.0f, 1.0f };	// 狙う相手がいないときの十字の色（水色）
static constexpr XMFLOAT4 FREE_RETICLE_DOT_COLOR{ 1.0f, 1.0f, 1.0f, 1.0f };	// 十字の真ん中の点の色（白）
static constexpr float FREE_RETICLE_LENGTH = 14.0f;		// 十字の線1本の長さ
static constexpr float FREE_RETICLE_GAP = 6.0f;			// 真ん中から線までのすき間
static constexpr float FREE_RETICLE_THICKNESS = 2.0f;	// 十字の線の太さ
static constexpr float CHARGE_GAUGE_RADIUS = 30.0f;		// レーザーの溜めの輪の半径（レティクルの中心から）
static constexpr int CHARGE_GAUGE_SEGMENTS = 48;		// 溜めの輪に並べる四角の数
static constexpr float CHARGE_GAUGE_SIZE = 4.0f;		// 溜めの輪の四角1つの大きさ
static constexpr XMFLOAT4 CHARGE_GAUGE_EMPTY_COLOR{ 1.0f, 1.0f, 1.0f, 0.25f };	// まだ溜まっていない所の色
static constexpr XMFLOAT4 CHARGE_GAUGE_COLOR{ 0.4f, 0.9f, 1.0f, 1.0f };		// 溜まった所の色（水色）
static constexpr XMFLOAT4 CHARGE_GAUGE_FULL_COLOR{ 1.0f, 0.95f, 0.4f, 1.0f };	// 溜めきったときの色（黄色。離すと砲を撃つ）
static constexpr XMFLOAT4 STRONGEST_ARROW_COLOR{ 1.0f, 0.82f, 0.25f, 1.0f };	// 最強カプセルの矢印と距離の色（金色）
static constexpr float STRONGEST_ARROW_MARGIN = 60.0f;	// 矢印を出す、画面の左右の端からの距離
static constexpr float STRONGEST_ARROW_TOP = 145.0f;	// 矢印を出す、画面の上の端からの距離（時計の台・KO 数の下）
static constexpr float STRONGEST_ARROW_BOTTOM = 165.0f;	// 矢印を出す、画面の下の端からの距離（腕パネル・自分の % の上）
static constexpr float STRONGEST_ARROW_LENGTH = 34.0f;	// 矢印の長さ
static constexpr float STRONGEST_ARROW_WIDTH = 30.0f;	// 矢印の根元の幅
static constexpr float STRONGEST_ARROW_TEXT_DOT = 3.0f;	// 距離の文字の点の大きさ
static constexpr float STRONGEST_ARROW_CENTER_HEIGHT = 0.9f;	// 矢印が指す、カプセルの床からの高さ
static constexpr float CHARGE_TEXT_DOT = 2.5f;			// 溜めきったときの「READY」のドットの大きさ
// 長押しのため技のゲージ（ハンマー・ナックル・モーニングスター。レーザーは上の輪）。
// 長押しでためている間だけ、自分のキャラの横に括弧の形の縦のゲージを出す（左手は左に「[」、右手は右に「]」）。下から上へ溜まる
static constexpr float HOLD_GAUGE_SIDE = 0.45f;			// キャラの中心から括弧までの横の距離（キャラの画面の高さに対する割合）
static constexpr float HOLD_GAUGE_SIDE_MIN = 40.0f;		// 括弧までの横の距離の最小（遠くて小さく映るとき）
static constexpr float HOLD_GAUGE_LENGTH = 0.8f;		// 括弧の縦の長さ（キャラの画面の高さに対する割合）
static constexpr float HOLD_GAUGE_LENGTH_MIN = 90.0f;	// 括弧の縦の長さの最小
static constexpr float HOLD_GAUGE_LENGTH_MAX = 260.0f;	// 括弧の縦の長さの最大
static constexpr float HOLD_GAUGE_HEIGHT = 10.0f;		// 括弧の縦の棒の太さ
static constexpr float HOLD_GAUGE_CAP = 14.0f;			// 括弧の上下の端から内側へ出す短い線の長さ
static constexpr float HOLD_GAUGE_CAP_THICKNESS = 3.0f;	// 上下の短い線の太さ
static constexpr int HOLD_GAUGE_SEGMENTS = 10;			// 縦の棒を分ける目盛りの数
static constexpr float HOLD_GAUGE_SEGMENT_GAP = 2.0f;	// 目盛りの間のすき間
static constexpr float HOLD_GAUGE_FRAME = 2.0f;			// 棒のまわりの黒いふちの太さ
static constexpr XMFLOAT4 HOLD_GAUGE_FRAME_COLOR{ 0.0f, 0.0f, 0.0f, 0.55f };	// ふちの色
static constexpr XMFLOAT4 HOLD_GAUGE_EMPTY_COLOR{ 1.0f, 1.0f, 1.0f, 0.2f };	// まだ溜まっていない目盛りの色
static constexpr XMFLOAT4 HOLD_GAUGE_LOW_COLOR{ 0.3f, 0.85f, 1.0f, 1.0f };	// ため始めの色（水色）
static constexpr XMFLOAT4 HOLD_GAUGE_MID_COLOR{ 1.0f, 0.9f, 0.25f, 1.0f };	// 半分の色（黄色）
static constexpr XMFLOAT4 HOLD_GAUGE_HIGH_COLOR{ 1.0f, 0.45f, 0.1f, 1.0f };	// もう少しで最大の色（オレンジ）
static constexpr XMFLOAT4 HOLD_GAUGE_FULL_COLOR{ 1.0f, 0.2f, 0.2f, 1.0f };	// 最大まで溜めたときの色（赤。白と交互に点滅）
static constexpr XMFLOAT4 HOLD_GAUGE_FLASH_COLOR{ 1.0f, 1.0f, 1.0f, 1.0f };	// 最大のときに点滅する白
static constexpr float HOLD_GAUGE_BLINK_HZ = 8.0f;		// 最大のときの点滅の速さ（1秒あたり）
static constexpr float HOLD_GAUGE_TEXT_DOT = 3.0f;		// 最大のときの「MAX」のドットの大きさ
// つかみの連打の表示。つかまれた人には「MASH!」と抜けるまでのゲージを出す
static constexpr float GRAB_PROMPT_Y = 150.0f;			// 画面の真ん中から文字の上端までの下への距離（ためゲージより下、自分の % より上）
static constexpr float GRAB_PROMPT_DOT = 5.0f;			// 「MASH!」のドットの大きさ
static constexpr float GRAB_PROMPT_SHAKE = 3.0f;		// 「MASH!」を左右に震わせる幅
static constexpr float GRAB_PROMPT_SHAKE_HZ = 25.0f;	// 震わせる速さ
static constexpr float GRAB_GAUGE_WIDTH = 240.0f;		// 抜けるまでのゲージの長さ
static constexpr float GRAB_GAUGE_HEIGHT = 12.0f;		// 抜けるまでのゲージの太さ
static constexpr float GRAB_GAUGE_GAP = 10.0f;			// 文字とゲージの間
static constexpr XMFLOAT4 GRAB_PROMPT_COLOR{ 1.0f, 0.35f, 0.3f, 1.0f };		// 「MASH!」の色（赤）
static constexpr XMFLOAT4 GRAB_PROMPT_FLASH_COLOR{ 1.0f, 1.0f, 1.0f, 1.0f };	// 「MASH!」と交互に光る白
static constexpr XMFLOAT4 GRAB_GAUGE_START_COLOR{ 1.0f, 0.3f, 0.25f, 1.0f };	// 抜け始めのゲージの色（赤）
static constexpr XMFLOAT4 GRAB_GAUGE_END_COLOR{ 0.35f, 1.0f, 0.45f, 1.0f };	// もう少しで抜けるゲージの色（緑）
static constexpr float FREE_RETICLE_DOT = 4.0f;			// 真ん中の点の大きさ

static constexpr float PERCENT_DIGIT_WIDTH = 14.0f;	// 頭の上の % の桁の幅
static constexpr float PERCENT_HEAD_OFFSET = 0.4f;	// 頭のてっぺんから、% を出す点までの高さ（ワールド）
static constexpr float PERCENT_SIGN_GAP = 4.0f;		// 数字と「%」の間


static constexpr float TITLE_DOT = 12.0f;			// 「PROTO」のドットの大きさ
static constexpr float TITLE_Y = 80.0f;
static constexpr float TITLE_PLAYERS_Y = 200.0f;
static constexpr float TITLE_PLAYER_LINE = 48.0f;
static constexpr float TITLE_PLAYER_X = 440.0f;
static constexpr float TITLE_DEVICE_X = 540.0f;
static constexpr float TITLE_DEVICE_NUMBER_X = 640.0f;
static constexpr float TITLE_CHARACTER_X = 700.0f;
static constexpr float TITLE_JOIN_Y = 415.0f;
static constexpr float TITLE_START_Y = 455.0f;
static constexpr float TITLE_EQUIP_Y = 497.0f;
static constexpr float MODE_EQUIP_Y = 540.0f;
static constexpr char TITLE_EQUIP_HELP[] = "EQUIP  DPAD LEFT RIGHT HAND / UP DOWN ARM";
static constexpr float TITLE_MOVE_Y = 540.0f;
static constexpr float TITLE_ARMS_Y = 580.0f;
static constexpr float TITLE_JUMP_Y = 620.0f;
static constexpr float RESULT_DOT = 10.0f;			// 「RESULT」のドットの大きさ
static constexpr float RESULT_Y = 70.0f;
static constexpr float RESULT_HEADER_Y = 175.0f;
static constexpr float RESULT_ROWS_Y = 230.0f;
static constexpr float RESULT_ROW_GAP = 48.0f;
static constexpr float RESULT_RANK_X = 390.0f;
static constexpr float RESULT_PLAYER_X = 640.0f;
static constexpr float RESULT_KO_X = 890.0f;
static constexpr float RESULT_DIGIT_WIDTH = 16.0f;
static constexpr float RESULT_MENU_Y = 440.0f;
static constexpr float RESULT_SELECT_Y = 610.0f;
static constexpr float RESULT_DECIDE_Y = 655.0f;
static constexpr float MENU_DOT = 7.0f;
static constexpr float MENU_LINE_GAP = 75.0f;		// メニューの上端どうしの間隔
static constexpr float MENU_HELP_DOT = 4.0f;
static constexpr float MENU_HOVER_MARGIN_X = 20.0f;
static constexpr float MENU_HOVER_MARGIN_Y = 8.0f;
static constexpr XMFLOAT4 MENU_HOVER_COLOR = { 1.0f, 1.0f, 1.0f, 0.2f };
static constexpr XMFLOAT4 MENU_SELECTED_COLOR = { 1.0f, 0.9f, 0.2f, 1.0f };
static constexpr XMFLOAT4 MENU_TEXT_COLOR = { 0.7f, 0.7f, 0.7f, 1.0f };
static constexpr float MODE_TITLE_Y = 45.0f;
static constexpr float MODE_FIRST_Y = 160.0f;
static constexpr float MODE_LINE = 72.0f;
static constexpr float MENU_BACK_Y = 670.0f;
static constexpr float ADDRESS_Y = 280.0f;
static constexpr float ADDRESS_LEFT = 300.0f;
static constexpr float ADDRESS_PART_WIDTH = 170.0f;
static constexpr float ADDRESS_DOT = 7.0f;
static constexpr float ADDRESS_HELP_Y = 440.0f;
static constexpr float HOST_ADDRESS_Y = 105.0f;
static constexpr float HOST_ADDRESS_LINE = 42.0f;
static constexpr float HOST_ADDRESS_DOT = 5.0f;
static constexpr float HOST_PLAYER_Y = 275.0f;
static constexpr float HOST_PLAYER_LINE = 32.0f;

static constexpr float WARNING_X = 12.0f; // 全画面の通信警告の左端
static constexpr float WARNING_Y = 12.0f;
static constexpr float WARNING_DOT = 3.0f;
static constexpr float WARNING_LINE = 30.0f;
static constexpr float WARNING_PADDING = 6.0f;
static constexpr XMFLOAT4 WARNING_COLOR = { 1.0f, 0.2f, 0.2f, 1.0f };
static constexpr XMFLOAT4 WARNING_BACKGROUND = { 0.0f, 0.0f, 0.0f, 0.85f };

void Hud::DrawControlGuide(CONTROL_GUIDE guide) const
{
	if (guide != CONTROL_GUIDE_KEYBOARD && guide != CONTROL_GUIDE_PAD) return;
	const int column = guide == CONTROL_GUIDE_KEYBOARD ? 1 : 2;
	const float height = CONTROL_GUIDE_LINE * CONTROL_GUIDE_LINE_COUNT + CONTROL_GUIDE_PADDING * 2.0f;
	const float left = (float)SCREEN_WIDTH - CONTROL_GUIDE_WIDTH;
	const float top = ((float)SCREEN_HEIGHT - height) * 0.5f;
	Number2DDrawBox({ left, top, CONTROL_GUIDE_WIDTH, height }, CONTROL_GUIDE_BACKGROUND);
	for (int line = 0; line < CONTROL_GUIDE_LINE_COUNT; ++line) {
		const float y = top + CONTROL_GUIDE_PADDING + line * CONTROL_GUIDE_LINE + (CONTROL_GUIDE_LINE - CONTROL_GUIDE_TEXT) * 0.5f;
		const float x = left + CONTROL_GUIDE_PADDING;
		Text2DDraw(m_GuideTexts[line][0], x, y, CONTROL_GUIDE_TEXT, GLYPH_ALIGN_LEFT, CONTROL_GUIDE_COLOR);
		Text2DDraw(m_GuideTexts[line][column], x + CONTROL_GUIDE_NAME_WIDTH, y, CONTROL_GUIDE_TEXT, GLYPH_ALIGN_LEFT, CONTROL_GUIDE_COLOR);
	}
}

void Hud::DrawCornerWarning(const NetSession& net) const
{
	const std::string warning = net.GetCornerWarningText();
	float y = WARNING_Y;
	size_t begin = 0;
	while (begin < warning.size()) {
		const size_t end = warning.find('\n', begin);
		const std::string line = warning.substr(begin, end == std::string::npos ? end : end - begin);
		Number2DDrawBox({ WARNING_X - WARNING_PADDING, y - WARNING_PADDING,
			GlyphCalcTextWidth(line.c_str(), WARNING_DOT) + WARNING_PADDING * 2.0f,
			WARNING_DOT * 7.0f + WARNING_PADDING * 2.0f }, WARNING_BACKGROUND);
		Number2DDrawText(line.c_str(), WARNING_X, y, WARNING_DOT, GLYPH_ALIGN_LEFT, WARNING_COLOR);
		if (end == std::string::npos) break;
		begin = end + 1;
		y += WARNING_LINE;
	}
}


// 人の番号（「1P」など）の横幅。
static float GetPlayerTagWidth(int slot, float digitWidth)
{
	return GlyphCalcNumberWidth(slot + 1, 1, digitWidth) + PLAYER_TAG_GAP + GlyphCalcTextWidth("P", digitWidth * 2.0f / 7.0f);
}

// 人の番号は7セグの数字とPを組み合わせる（文字の2〜4を新しく作らない）。
void Hud::DrawPlayerTag(int slot, float centerX, float y, float digitWidth, float alpha) const
{
	const float dot = digitWidth * 2.0f / 7.0f;
	const float numberWidth = GlyphCalcNumberWidth(slot + 1, 1, digitWidth);
	const float left = centerX - GetPlayerTagWidth(slot, digitWidth) * 0.5f;
	XMFLOAT4 color = Fighter::GetPlayerColor(slot);
	color.w *= alpha;
	Number2DDrawNumber(slot + 1, 1, left, y, digitWidth, GLYPH_ALIGN_LEFT, color);
	Number2DDrawText("P", left + numberWidth + PLAYER_TAG_GAP, y, dot, GLYPH_ALIGN_LEFT, color);
}

bool Hud::ShowsCrown(int slot) const
{
	// 1位は描くたびに求め直す（KO 数が変わればすぐ王冠が移る）。
	return m_Match->GetRemainingSeconds() <= CROWN_REMAINING_SECONDS && m_Fighters->IsScoreLeader(slot);
}

float Hud::GetCrownAspect(void) const
{
	// 画像が読めなかったときも、右上の「1P」の位置は正方形の王冠があるものとして決める。
	const float aspect = Text2DGetAspect(m_CrownImage);
	return aspect > 0.0f ? aspect : 1.0f;
}

void Hud::DrawCrown(int slot, float x, float y, float height, GLYPH_ALIGN align) const
{
	Text2DDraw(m_CrownImage, x, y, height, align, Fighter::GetPlayerColor(slot));
}

void Hud::AddScreenFlash(const SCREEN_FLASH& flash)
{
	m_Flash.Edge = fminf(1.0f, m_Flash.Edge + flash.Edge);
	m_Flash.Full = fminf(1.0f, m_Flash.Full + flash.Full);
	m_Flash.Lines = fminf(1.0f, m_Flash.Lines + flash.Lines);
}

// 決まった角度から少しずらした向きに、画面のふちから真ん中へ細く尖る線を並べる（毎回同じ並び。強さで長さと濃さが減る）。
void Hud::DrawSpeedLines(void) const
{
	if (m_Flash.Lines <= 0.0f) return;
	const float centerX = m_Width * 0.5f, centerY = m_Height * 0.5f;
	const float reach = sqrtf(centerX * centerX + centerY * centerY); // 真ん中から角までの長さ（ふちの外から描き始める）
	const XMFLOAT4 color{ 1.0f, 1.0f, 1.0f, SPEED_LINE_ALPHA * m_Flash.Lines };
	for (int i = 0; i < SPEED_LINE_COUNT; ++i) {
		// 角度・長さを線ごとに少しばらつかせる（番号から作る決まった値）。
		const float jitter = static_cast<float>((i * 37 + 11) % 17) / 16.0f; // 0〜1
		const float angle = (static_cast<float>(i) + jitter * 0.6f) * (6.2831853f / SPEED_LINE_COUNT);
		const float dirX = cosf(angle), dirY = sinf(angle);
		const float length = reach * SPEED_LINE_LENGTH * (0.6f + 0.4f * jitter) * m_Flash.Lines;
		const float baseX = centerX + dirX * reach, baseY = centerY + dirY * reach;
		const float tipX = centerX + dirX * (reach - length), tipY = centerY + dirY * (reach - length);
		const float sideX = -dirY * SPEED_LINE_WIDTH * 0.5f, sideY = dirX * SPEED_LINE_WIDTH * 0.5f;
		// 裏向きの面は描かれないので、角の並びを逆にしたものも描く（最強カプセルの矢印と同じ）。
		const QUAD2D line{ { baseX + sideX, tipX, baseX - sideX, tipX }, { baseY + sideY, tipY, baseY - sideY, tipY } };
		const QUAD2D reversed{ { baseX - sideX, tipX, baseX + sideX, tipX }, { baseY - sideY, tipY, baseY + sideY, tipY } };
		Number2DDrawQuad(line, color);
		Number2DDrawQuad(reversed, color);
	}
}

void Hud::DrawScreenFlash(void) const
{
	if (m_Flash.Full > 0.0f) Number2DDrawBox({ 0.0f, 0.0f, m_Width, m_Height }, { 1.0f, 1.0f, 1.0f, FULL_FLASH_ALPHA * m_Flash.Full });
	DrawSpeedLines();
	if (m_Flash.Edge <= 0.0f) return;
	// 外側の太い帯と内側の細い帯を重ね、ふちほど濃く見せる。
	for (int layer = 0; layer < 2; ++layer) {
		const float t = EDGE_FLASH_THICKNESS * (layer == 0 ? 1.0f : 0.5f);
		const XMFLOAT4 color{ 1.0f, 1.0f, 1.0f, EDGE_FLASH_ALPHA * 0.5f * m_Flash.Edge };
		Number2DDrawBox({ 0.0f, 0.0f, m_Width, t }, color);
		Number2DDrawBox({ 0.0f, m_Height - t, m_Width, t }, color);
		Number2DDrawBox({ 0.0f, t, t, m_Height - t * 2.0f }, color);
		Number2DDrawBox({ m_Width - t, t, t, m_Height - t * 2.0f }, color);
	}
}

void Hud::DrawPercent(float percent, float centerX, float y, float digitWidth, float pop) const
{
	// % に合わせて白 → 黄 → オレンジ → 赤 → 暗い赤にし、増えた瞬間は大きくして震わせる。
	const DAMAGE_COLOR damage = DamageColorCalcText(percent);
	const XMFLOAT4 color{ damage.R, damage.G, damage.B, 1.0f };
	const float grow = digitWidth * PERCENT_POP_SCALE * pop;
	digitWidth += grow;
	centerX += sinf(GameTimeGetElapsed() * 80.0f) * PERCENT_POP_JITTER * pop;
	y -= grow;
	const int value = GlyphCalcDisplayPercent(percent);
	const float dot = digitWidth * 2.0f / 7.0f;
	const float numberWidth = GlyphCalcNumberWidth(value, 1, digitWidth);
	const float width = numberWidth + PERCENT_SIGN_GAP + GlyphCalcTextWidth("%", dot);
	const float left = centerX - width * 0.5f;
	Number2DDrawNumber(value, 1, left, y, digitWidth, GLYPH_ALIGN_LEFT, color);
	Number2DDrawText("%", left + numberWidth + PERCENT_SIGN_GAP, y, dot, GLYPH_ALIGN_LEFT, color);
}

float Hud::GetSelfTagRight(void) const
{
	return m_Width - SELF_CROWN_MARGIN - SELF_PERCENT_WIDTH * 2.0f * GetCrownAspect() - CROWN_TAG_GAP;
}

float Hud::PushBelowTopHud(float centerX, float top) const
{
	const float scoreWidth = fmaxf(GlyphCalcTextWidth("KO", MENU_HELP_DOT), GlyphCalcNumberWidth(m_Fighters->GetScore(m_Slot), 1, SCORE_DIGIT_WIDTH));
	const float tagLeft = GetSelfTagRight() - GetPlayerTagWidth(m_Slot, SELF_PERCENT_WIDTH);
	const RECT2D blocks[] = {
		VisorHud::GetClockRect(m_Width),
		{ SCORE_X, HUD_LABEL_Y, scoreWidth, SCORE_Y + SCORE_DIGIT_WIDTH * 2.0f - HUD_LABEL_Y },
		{ tagLeft, HUD_LABEL_Y, m_Width - SELF_CROWN_MARGIN - tagLeft, SELF_PERCENT_WIDTH * 2.0f },
	};
	const RECT2D label{ centerX - HEAD_LABEL_WIDTH * 0.5f, top, HEAD_LABEL_WIDTH, 0.0f };
	float pushed = top;
	for (const RECT2D& block : blocks) pushed = fmaxf(pushed, QuadCalcPushBelow(label, block, HEAD_LABEL_GAP, HEAD_LABEL_SLOPE));
	// 時計の下に撃破のお知らせが出ている間は、その下へもずらす（幅は時計と同じとみなす）。
	if (m_KoNotices.GetCount() > 0) {
		const RECT2D clock = VisorHud::GetClockRect(m_Width);
		const RECT2D notices{ clock.X, clock.Y + clock.Height, clock.Width, KO_NOTICE_GAP + KO_NOTICE_LINE * m_KoNotices.GetCount() };
		pushed = fmaxf(pushed, QuadCalcPushBelow(label, notices, HEAD_LABEL_GAP, HEAD_LABEL_SLOPE));
	}
	return pushed;
}

bool Hud::CalcHeadLabel(int index, HEAD_LABEL* label) const
{
	// 頭のてっぺん（縦のカプセルの上の端 ＋ 半径）の少し上
	const CAPSULE body = m_Fighters->GetTarget(index, m_Slot).Body;
	const float top = (body.Start.Y > body.End.Y ? body.Start.Y : body.End.Y) + body.Radius;
	const XMFLOAT3 head = { body.Start.X, top + PERCENT_HEAD_OFFSET, body.Start.Z };
	XMFLOAT2 screen;
	if (!m_Camera->WorldToScreen(head, &screen)) return false;
	screen.x /= m_Scale;
	screen.y /= m_Scale;

	// 番号が出るのは人と CPU（ダミー以外）。王冠は番号の上、番号のないキャラは % のすぐ上（段の間は同じ）。
	const int rows = (m_Fighters->GetFighter(index).IsHuman() ? 1 : 0) + (ShowsCrown(index) ? 1 : 0);
	label->X = screen.x;
	label->PercentY = screen.y - PERCENT_DIGIT_WIDTH * 2.0f;
	label->Top = label->PercentY - PLAYER_TAG_LINE * rows;

	// 体が画面の上へ出ていったら、ずらさずにいっしょに画面の外へ出す。
	const float bottom = (body.Start.Y < body.End.Y ? body.Start.Y : body.End.Y) - body.Radius;
	XMFLOAT2 feet;
	if (!m_Camera->WorldToScreen({ body.Start.X, bottom, body.Start.Z }, &feet) || feet.y <= 0.0f) return true;
	const float shift = PushBelowTopHud(label->X, label->Top) - label->Top;
	label->PercentY += shift;
	label->Top += shift;
	return true;
}

// 相手の頭の上に%を出す。人には1P〜4Pも表示する。
void Hud::DrawFighterPercent(int index) const
{
	if (index == m_Slot || !m_Fighters->IsActive(index) || m_Fighters->IsHidden(index)) return;
	HEAD_LABEL label;
	if (!CalcHeadLabel(index, &label)) return;
	DrawPercent(m_Fighters->GetPercent(index), label.X, label.PercentY, PERCENT_DIGIT_WIDTH, m_PercentPops[index]);
	if (m_Fighters->GetFighter(index).IsHuman()) {
		DrawPlayerTag(index, label.X, label.PercentY - PLAYER_TAG_LINE, PLAYER_TAG_WIDTH);
	}
	if (ShowsCrown(index)) DrawCrown(index, label.X, label.Top, PLAYER_TAG_WIDTH * 2.0f, GLYPH_ALIGN_CENTER);
}


void Hud::Reset(void)
{
	m_Flash = {};
	m_KoBanners.Reset();
	m_KoNotices.Reset();
	m_SeenKoRecords = m_Fighters != nullptr ? m_Fighters->GetKoRecordCount() : 0;
}

void Hud::UpdateKoNotices(float dt)
{
	m_KoBanners.Update(dt, KoBannerCalcLife(KO_BANNER));
	m_KoNotices.Update(dt, KO_NOTICE_SECONDS);
	const int count = m_Fighters->GetKoRecordCount();
	if (count < m_SeenKoRecords) {
		// 試合をやり直した（記録が数え直しになった）。前の試合の表示も消す。
		m_SeenKoRecords = 0;
		m_KoBanners.Reset();
		m_KoNotices.Reset();
	}
	// 1フレームで覚えきれないほど増えていたら、新しい分だけ読む。
	if (count - m_SeenKoRecords > KO_RECORD_KEEP) m_SeenKoRecords = count - KO_RECORD_KEEP;
	for (; m_SeenKoRecords < count; ++m_SeenKoRecords) {
		const KO_RECORD& record = m_Fighters->GetKoRecord(m_SeenKoRecords);
		if (record.Killer == m_Slot) m_KoBanners.Add(record.Killer, record.Victim);
		else m_KoNotices.Add(record.Killer, record.Victim);
	}
}

void Hud::DrawKoBanner(void) const
{
	// 古いものから描き、新しい「KO!」を上に重ねる。
	for (int i = m_KoBanners.GetCount() - 1; i >= 0; --i) {
		const KO_NOTICE& banner = m_KoBanners.Get(i);
		const KO_BANNER_POSE pose = KoBannerCalcPose(banner.Age, KO_BANNER);
		if (pose.Alpha <= 0.0f) continue;
		// 真ん中から、左上の KO 数の数字の所へ飛ばす。
		const float startX = m_Width * 0.5f, startY = m_Height * KO_BANNER_Y;
		const float endX = SCORE_X + SCORE_DIGIT_WIDTH * 0.5f, endY = SCORE_Y + SCORE_DIGIT_WIDTH;
		const float x = startX + (endX - startX) * pose.Fly;
		const float y = startY + (endY - startY) * pose.Fly;
		const float dot = KO_BANNER_DOT * pose.Scale;
		const XMFLOAT4 color{ KO_BANNER_COLOR.x, KO_BANNER_COLOR.y, KO_BANNER_COLOR.z, KO_BANNER_COLOR.w * pose.Alpha };
		// 「KO!」と「+1」を1行に並べ、行の真ん中を x にそろえる。
		const float koWidth = GlyphCalcTextWidth("KO!", dot);
		const float gap = dot * 6.0f * KO_BANNER_PLUS_GAP;
		const float left = x - (koWidth + gap + GlyphCalcTextWidth("+1", dot)) * 0.5f;
		const float top = y - dot * 3.5f;
		Number2DDrawText("KO!", left, top, dot, GLYPH_ALIGN_LEFT, color);
		Number2DDrawText("+1", left + koWidth + gap, top, dot, GLYPH_ALIGN_LEFT, color);
		// 倒した相手の番号は、真ん中にいる間だけ下に出す。
		if (pose.Fly <= 0.0f) DrawPlayerTag(banner.Victim, x, top + dot * 9.0f, KO_BANNER_TAG_WIDTH * pose.Scale);
	}
}

void Hud::DrawKoNotices(void) const
{
	const RECT2D clock = VisorHud::GetClockRect(m_Width);
	const float centerX = m_Width * 0.5f;
	const float tagHeight = KO_NOTICE_TAG_WIDTH * 2.0f;
	for (int i = 0; i < m_KoNotices.GetCount(); ++i) {
		const KO_NOTICE& notice = m_KoNotices.Get(i);
		const float alpha = fminf(1.0f, (KO_NOTICE_SECONDS - notice.Age) / KO_NOTICE_FADE_SECONDS);
		if (alpha <= 0.0f) continue;
		// 「1P KO 3P」を1行に並べて、時計の下の真ん中にそろえる（新しいものが上）。
		const float killerWidth = GetPlayerTagWidth(notice.Killer, KO_NOTICE_TAG_WIDTH);
		const float koWidth = GlyphCalcTextWidth("KO", KO_NOTICE_DOT);
		const float victimWidth = GetPlayerTagWidth(notice.Victim, KO_NOTICE_TAG_WIDTH);
		const float width = killerWidth + koWidth + victimWidth + KO_NOTICE_WORD_GAP * 2.0f;
		const float left = centerX - width * 0.5f;
		const float y = clock.Y + clock.Height + KO_NOTICE_GAP + KO_NOTICE_LINE * i;
		DrawPlayerTag(notice.Killer, left + killerWidth * 0.5f, y, KO_NOTICE_TAG_WIDTH, alpha);
		const XMFLOAT4 color{ TEXT_COLOR.x, TEXT_COLOR.y, TEXT_COLOR.z, TEXT_COLOR.w * alpha };
		Number2DDrawText("KO", left + killerWidth + KO_NOTICE_WORD_GAP, y + (tagHeight - KO_NOTICE_DOT * 7.0f) * 0.5f,
			KO_NOTICE_DOT, GLYPH_ALIGN_LEFT, color);
		DrawPlayerTag(notice.Victim, left + width - victimWidth * 0.5f, y, KO_NOTICE_TAG_WIDTH, alpha);
	}
}

void Hud::Update(void)
{
	const float dt = GameTimeGetDeltaTime();
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const float percent = m_Fighters->GetPercent(i);
		if (percent > m_LastPercents[i] + 0.01f) m_PercentPops[i] = fminf(1.0f, POP_BASE + (percent - m_LastPercents[i]) * POP_PER_PERCENT);
		else m_PercentPops[i] = fmaxf(0.0f, m_PercentPops[i] - dt / POP_SECONDS);
		m_LastPercents[i] = percent;
	}
	const int score = m_Fighters->GetScore(m_Slot);
	if (score > m_LastScore) m_ScorePop = 1.0f;
	else m_ScorePop = fmaxf(0.0f, m_ScorePop - dt / POP_SECONDS);
	m_LastScore = score;
	m_Flash.Edge = fmaxf(0.0f, m_Flash.Edge - dt / EDGE_FLASH_SECONDS);
	m_Flash.Full = fmaxf(0.0f, m_Flash.Full - dt / FULL_FLASH_SECONDS);
	m_Flash.Lines = fmaxf(0.0f, m_Flash.Lines - dt / SPEED_LINES_SECONDS);
	UpdateKoNotices(dt);
}

// ハードロック・ソフトロックで狙っている相手の体をかぎ括弧で囲み、下に距離を出す（ハードは黄色、ソフトは緑。状態の名前は出さない）。
// 狙う相手がいないときは画面の真ん中に十字を出す。
void Hud::DrawReticle(void) const
{
	const int target = m_Camera->GetTarget();
	const bool soft = m_Camera->GetMode() == CAMERA_MODE_SOFT;
	const XMFLOAT4 lockColor = soft ? SOFT_RETICLE_COLOR : LOCK_RETICLE_COLOR;
	if (target >= 0 && m_Fighters->IsActive(target) && !m_Fighters->IsHidden(target)) {
		const CAPSULE body = m_Fighters->GetTarget(target, m_Slot).Body;
		const float top = (body.Start.Y > body.End.Y ? body.Start.Y : body.End.Y) + body.Radius;
		const float bottom = (body.Start.Y < body.End.Y ? body.Start.Y : body.End.Y) - body.Radius;
		XMFLOAT2 topScreen, bottomScreen;
		if (!m_Camera->WorldToScreen({ body.Start.X, top, body.Start.Z }, &topScreen)) return;
		if (!m_Camera->WorldToScreen({ body.Start.X, bottom, body.Start.Z }, &bottomScreen)) return;
		const float centerX = (topScreen.x + bottomScreen.x) * 0.5f / m_Scale;
		const float centerY = (topScreen.y + bottomScreen.y) * 0.5f / m_Scale;
		float halfH = fabsf(bottomScreen.y - topScreen.y) * 0.5f / m_Scale * LOCK_RETICLE_PADDING;
		halfH = halfH < LOCK_RETICLE_MIN_HALF ? LOCK_RETICLE_MIN_HALF : (halfH > LOCK_RETICLE_MAX_HALF ? LOCK_RETICLE_MAX_HALF : halfH);
		const float halfW = halfH * LOCK_RETICLE_ASPECT;
		const float corner = (halfW < halfH ? halfW : halfH) * LOCK_RETICLE_CORNER;
		const float t = LOCK_RETICLE_THICKNESS;
		const float left = centerX - halfW, right = centerX + halfW;
		const float upper = centerY - halfH, lower = centerY + halfH;
		const RECT2D corners[] = {
			{ left, upper, corner, t }, { left, upper, t, corner },						// 左上
			{ right - corner, upper, corner, t }, { right - t, upper, t, corner },		// 右上
			{ left, lower - t, corner, t }, { left, lower - corner, t, corner },		// 左下
			{ right - corner, lower - t, corner, t }, { right - t, lower - corner, t, corner },	// 右下
		};
		Number2DDrawRects(corners, (int)(sizeof(corners) / sizeof(corners[0])), lockColor);

		// 自分の足元から相手の足元までの距離（メートル）
		const XMFLOAT3 self = m_Fighters->GetFighter(m_Slot).GetPosition();
		const float dx = body.Start.X - self.x, dy = bottom - self.y, dz = body.Start.Z - self.z;
		char text[32];
		snprintf(text, sizeof(text), "%dM", (int)(sqrtf(dx * dx + dy * dy + dz * dz) + 0.5f));
		Number2DDrawText(text, left, lower + LOCK_TEXT_GAP, LOCK_TEXT_DOT, GLYPH_ALIGN_LEFT, lockColor);
		DrawChargeGauge(centerX, centerY);
		return;
	}

	const float cx = m_Width * 0.5f, cy = m_Height * 0.5f;
	const float g = FREE_RETICLE_GAP, l = FREE_RETICLE_LENGTH, t = FREE_RETICLE_THICKNESS;
	const RECT2D cross[] = {
		{ cx - g - l, cy - t * 0.5f, l, t }, { cx + g, cy - t * 0.5f, l, t },	// 左・右
		{ cx - t * 0.5f, cy - g - l, t, l }, { cx - t * 0.5f, cy + g, t, l },	// 上・下
	};
	Number2DDrawRects(cross, (int)(sizeof(cross) / sizeof(cross[0])), FREE_RETICLE_COLOR);
	Number2DDrawBox({ cx - FREE_RETICLE_DOT * 0.5f, cy - FREE_RETICLE_DOT * 0.5f, FREE_RETICLE_DOT, FREE_RETICLE_DOT }, FREE_RETICLE_DOT_COLOR);
	DrawChargeGauge(cx, cy);
}

// レーザーを溜めている間だけ、レティクルの周りに輪を出し、上から右回りに溜まった分を明るくする。溜めきったら黄色にして「READY」。
void Hud::DrawChargeGauge(float centerX, float centerY) const
{
	const float charge = m_Arms->GetAimCharge();
	if (charge < 0.0f) return;
	const bool full = charge >= 1.0f;
	const int filled = (int)(charge * CHARGE_GAUGE_SEGMENTS);
	RECT2D lit[CHARGE_GAUGE_SEGMENTS], empty[CHARGE_GAUGE_SEGMENTS];
	int litCount = 0, emptyCount = 0;
	for (int i = 0; i < CHARGE_GAUGE_SEGMENTS; ++i) {
		const float angle = XM_2PI * (i + 0.5f) / CHARGE_GAUGE_SEGMENTS;
		const RECT2D box{ centerX + sinf(angle) * CHARGE_GAUGE_RADIUS - CHARGE_GAUGE_SIZE * 0.5f,
			centerY - cosf(angle) * CHARGE_GAUGE_RADIUS - CHARGE_GAUGE_SIZE * 0.5f, CHARGE_GAUGE_SIZE, CHARGE_GAUGE_SIZE };
		if (i < filled) lit[litCount++] = box;
		else empty[emptyCount++] = box;
	}
	if (emptyCount > 0) Number2DDrawRects(empty, emptyCount, CHARGE_GAUGE_EMPTY_COLOR);
	if (litCount > 0) Number2DDrawRects(lit, litCount, full ? CHARGE_GAUGE_FULL_COLOR : CHARGE_GAUGE_COLOR);
	if (full) Number2DDrawText("READY", centerX, centerY + CHARGE_GAUGE_RADIUS + CHARGE_GAUGE_SIZE + LOCK_TEXT_GAP, CHARGE_TEXT_DOT, GLYPH_ALIGN_CENTER, CHARGE_GAUGE_FULL_COLOR);
}

// 2つの色の間を t（0〜1）で混ぜる。
static XMFLOAT4 MixColor(const XMFLOAT4& a, const XMFLOAT4& b, float t)
{
	return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t };
}

// ための割合の色：水色 → 黄色 → オレンジ。最大なら赤と白で点滅する。
static XMFLOAT4 HoldGaugeColor(float ratio)
{
	if (ratio >= 1.0f) {
		const bool flash = fmodf(GameTimeGetElapsed() * HOLD_GAUGE_BLINK_HZ, 1.0f) < 0.5f;
		return flash ? HOLD_GAUGE_FLASH_COLOR : HOLD_GAUGE_FULL_COLOR;
	}
	if (ratio < 0.5f) return MixColor(HOLD_GAUGE_LOW_COLOR, HOLD_GAUGE_MID_COLOR, ratio * 2.0f);
	return MixColor(HOLD_GAUGE_MID_COLOR, HOLD_GAUGE_HIGH_COLOR, (ratio - 0.5f) * 2.0f);
}

// 長押しのため技を構えている手だけ、自分のキャラの横に括弧の形の縦のゲージを出す（左手は左に「[」、右手は右に「]」）。
void Hud::DrawHoldGauges(void) const
{
	if (m_Arms->GetHoldCharge(0) < 0.0f && m_Arms->GetHoldCharge(1) < 0.0f) return;
	// 自分のキャラの足元と頭のてっぺんを画面へ写し、括弧の位置と長さを決める。
	const Fighter& self = m_Fighters->GetFighter(m_Slot);
	const XMFLOAT3 foot = self.GetPosition();
	XMFLOAT2 bottomScreen, topScreen;
	if (!m_Camera->WorldToScreen(foot, &bottomScreen)) return;
	if (!m_Camera->WorldToScreen({ foot.x, foot.y + self.GetHeight(), foot.z }, &topScreen)) return;
	const float cx = (bottomScreen.x + topScreen.x) * 0.5f / m_Scale;
	const float cy = (bottomScreen.y + topScreen.y) * 0.5f / m_Scale;
	const float bodyHeight = fabsf(bottomScreen.y - topScreen.y) / m_Scale;
	const float side = fmaxf(HOLD_GAUGE_SIDE_MIN, bodyHeight * HOLD_GAUGE_SIDE);
	const float length = fminf(HOLD_GAUGE_LENGTH_MAX, fmaxf(HOLD_GAUGE_LENGTH_MIN, bodyHeight * HOLD_GAUGE_LENGTH));
	const float top = cy - length * 0.5f;
	const float segment = (length - HOLD_GAUGE_SEGMENT_GAP * (HOLD_GAUGE_SEGMENTS - 1)) / HOLD_GAUGE_SEGMENTS;
	const float w = HOLD_GAUGE_HEIGHT, f = HOLD_GAUGE_FRAME, cap = HOLD_GAUGE_CAP, t = HOLD_GAUGE_CAP_THICKNESS;
	for (int hand = 0; hand < 2; ++hand) {
		const float ratio = m_Arms->GetHoldCharge(hand);
		if (ratio < 0.0f) continue;
		const XMFLOAT4 color = HoldGaugeColor(ratio);
		// 縦の棒の左端。左手はキャラの左、右手は右。
		const float left = hand == 0 ? cx - side - w : cx + side;
		// 上下の端から、キャラの側（内側）へ短い線を出して括弧の形にする。
		const float capLeft = hand == 0 ? left : left + w - cap;
		Number2DDrawBox({ left - f, top - f, w + f * 2.0f, length + f * 2.0f }, HOLD_GAUGE_FRAME_COLOR);
		Number2DDrawBox({ capLeft - f, top - f, cap + f * 2.0f, t + f * 2.0f }, HOLD_GAUGE_FRAME_COLOR);
		Number2DDrawBox({ capLeft - f, top + length - t - f, cap + f * 2.0f, t + f * 2.0f }, HOLD_GAUGE_FRAME_COLOR);
		Number2DDrawBox({ capLeft, top, cap, t }, color);
		Number2DDrawBox({ capLeft, top + length - t, cap, t }, color);
		// 目盛りは下から上へ溜まる。最後の目盛りは溜まった分だけ伸ばす。
		const float filled = ratio * HOLD_GAUGE_SEGMENTS;
		for (int i = 0; i < HOLD_GAUGE_SEGMENTS; ++i) {
			const float y = top + length - (i + 1) * segment - i * HOLD_GAUGE_SEGMENT_GAP;
			Number2DDrawBox({ left, y, w, segment }, HOLD_GAUGE_EMPTY_COLOR);
			const float part = fminf(1.0f, filled - i);
			if (part <= 0.0f) continue;
			const float height = segment * part;
			Number2DDrawBox({ left, y + segment - height, w, height }, color);
		}
		if (ratio >= 1.0f) Number2DDrawText("MAX", left + w * 0.5f, top - f - LOCK_TEXT_GAP - HOLD_GAUGE_TEXT_DOT * 7.0f,
			HOLD_GAUGE_TEXT_DOT, GLYPH_ALIGN_CENTER, color);
	}
}

// つかまれている間は「MASH!」と抜けるまでのゲージを出す（触手の締め付けは自動なので、つかんだ人には何も出さない）。
void Hud::DrawGrabPrompt(void) const
{
	const float cx = m_Width * 0.5f, top = m_Height * 0.5f + GRAB_PROMPT_Y;
	const float now = GameTimeGetElapsed();
	const float escape = m_Fighters->GetEscapeProgress(m_Slot);
	if (escape >= 0.0f) {
		const bool flash = fmodf(now * HOLD_GAUGE_BLINK_HZ, 1.0f) < 0.5f;
		const float shake = sinf(now * GRAB_PROMPT_SHAKE_HZ * XM_2PI) * GRAB_PROMPT_SHAKE;
		Number2DDrawText("MASH!", cx + shake, top, GRAB_PROMPT_DOT, GLYPH_ALIGN_CENTER, flash ? GRAB_PROMPT_FLASH_COLOR : GRAB_PROMPT_COLOR);
		const float gaugeTop = top + GRAB_PROMPT_DOT * 7.0f + GRAB_GAUGE_GAP;
		const float left = cx - GRAB_GAUGE_WIDTH * 0.5f, f = HOLD_GAUGE_FRAME;
		Number2DDrawBox({ left - f, gaugeTop - f, GRAB_GAUGE_WIDTH + f * 2.0f, GRAB_GAUGE_HEIGHT + f * 2.0f }, HOLD_GAUGE_FRAME_COLOR);
		Number2DDrawBox({ left, gaugeTop, GRAB_GAUGE_WIDTH, GRAB_GAUGE_HEIGHT }, HOLD_GAUGE_EMPTY_COLOR);
		if (escape > 0.0f) Number2DDrawBox({ left, gaugeTop, GRAB_GAUGE_WIDTH * escape, GRAB_GAUGE_HEIGHT },
			MixColor(GRAB_GAUGE_START_COLOR, GRAB_GAUGE_END_COLOR, escape));
	}
}

void Hud::DrawMenuItem(const char* text, float y, bool selected) const
{
	const float centerX = (float)SCREEN_WIDTH * 0.5f;
	if (selected) {
		const float width = GlyphCalcTextWidth(text, MENU_DOT);
		Number2DDrawBox({ centerX - width * 0.5f - MENU_HOVER_MARGIN_X, y - MENU_HOVER_MARGIN_Y,
			width + MENU_HOVER_MARGIN_X * 2.0f, MENU_DOT * 7.0f + MENU_HOVER_MARGIN_Y * 2.0f }, MENU_HOVER_COLOR);
	}
	Number2DDrawText(text, centerX, y, MENU_DOT, GLYPH_ALIGN_CENTER, selected ? MENU_SELECTED_COLOR : MENU_TEXT_COLOR);
}

void Hud::DrawMenuHelp(float selectY, float decideY) const
{
	const float centerX = (float)SCREEN_WIDTH * 0.5f;
	Number2DDrawText("1P SELECT  STICK / W S", centerX, selectY, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
	Number2DDrawText("1P OK  O / ENTER", centerX, decideY, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
}

void Hud::SetViewSize(float width, float height)
{
	m_Scale = fminf(width / (float)SCREEN_WIDTH, height / (float)SCREEN_HEIGHT);
	m_Width = width / m_Scale;
	m_Height = height / m_Scale;
}

void Hud::DrawScene(const VersusCalc& participants, const NetSession& net, const SessionAddressCalc& address,
	const std::array<CHARACTER_TYPE, FIGHTER_COUNT>& characters) const
{
	const float centerX = (float)SCREEN_WIDTH * 0.5f;
	const SCENE scene = m_Scene->GetScene();
	if (scene == SCENE_GAME_START || scene == SCENE_MODE_SELECT || scene == SCENE_JOIN_ADDRESS) {
		Number2DDrawBox({ 0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT }, COVER_COLOR);
		if (scene == SCENE_GAME_START) {
			Number2DDrawText("PROTO", centerX, TITLE_Y, TITLE_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			DrawMenuItem("GAME START", ADDRESS_Y, true);
			Number2DDrawText("O / ENTER", centerX, ADDRESS_HELP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			return;
		}
		if (scene == SCENE_MODE_SELECT) {
			Number2DDrawText("MODE SELECT", centerX, MODE_TITLE_Y, MENU_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			const char* items[MODE_ITEM_COUNT] = { "SOLO", "LOCAL VS", "ONLINE HOST", "ONLINE JOIN", "BACK" };
			for (int item = 0; item < MODE_ITEM_COUNT; ++item) {
				DrawMenuItem(items[item], MODE_FIRST_Y + item * MODE_LINE, m_Scene->GetCursor() == item);
			}
			// 下の「BACK」と重ならないよう、タイトルの説明と同じ高さに置く。
			if (m_Scene->GetRule() == GAME_RULE_DEBUG) {
				Number2DDrawText(TITLE_EQUIP_HELP, centerX, MODE_EQUIP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			}
			Number2DDrawText("SELECT  UP DOWN / W S / DPAD", centerX, TITLE_ARMS_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			Number2DDrawText("OK  O / ENTER", centerX, TITLE_JUMP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		}
		else {
			Number2DDrawText("ONLINE JOIN", centerX, MODE_TITLE_Y, MENU_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			Number2DDrawText("HOST IP", centerX, MODE_FIRST_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			for (int part = 0; part < 4; ++part) {
				const float x = ADDRESS_LEFT + part * ADDRESS_PART_WIDTH;
				const XMFLOAT4 color = part == address.GetCursor() ? MENU_SELECTED_COLOR : TEXT_COLOR;
				if (part == address.GetCursor()) {
					Number2DDrawBox({ x - MENU_HOVER_MARGIN_X, ADDRESS_Y - MENU_HOVER_MARGIN_Y,
						ADDRESS_PART_WIDTH - MENU_HOVER_MARGIN_X, ADDRESS_DOT * 7.0f + MENU_HOVER_MARGIN_Y * 2.0f }, MENU_HOVER_COLOR);
				}
				Number2DDrawText(address.GetPart(part).c_str(), x, ADDRESS_Y, ADDRESS_DOT, GLYPH_ALIGN_LEFT, color);
				if (part < 3) Number2DDrawText(".", x + ADDRESS_PART_WIDTH - MENU_HOVER_MARGIN_X,
					ADDRESS_Y, ADDRESS_DOT, GLYPH_ALIGN_LEFT, TEXT_COLOR);
			}
			Number2DDrawText("KEY  0 1 2 3 4 5 6 7 8 9 .", centerX, ADDRESS_HELP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			Number2DDrawText("DPAD  LEFT RIGHT / UP DOWN", centerX, ADDRESS_HELP_Y + TITLE_PLAYER_LINE,
				MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			Number2DDrawText("BACKSPACE  DELETE / EMPTY BACK", centerX, TITLE_MOVE_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
			Number2DDrawText(address.IsValid() ? "JOIN  O / ENTER" : "ENTER IP  0 TO 255", centerX, RESULT_SELECT_Y,
				MENU_HELP_DOT, GLYPH_ALIGN_CENTER, address.IsValid() ? MENU_SELECTED_COLOR : MENU_TEXT_COLOR);
		}
		Number2DDrawText(scene == SCENE_JOIN_ADDRESS ? "BACK  X" : "BACK  X / BACKSPACE",
			centerX, MENU_BACK_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		return;
	}

	if (m_Scene->GetScene() == SCENE_TITLE) {
		Number2DDrawBox({ 0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT }, COVER_COLOR);
		Number2DDrawText(net.IsOnline() ? (net.IsHost() ? "ONLINE HOST" : "ONLINE JOIN") : "LOCAL VS",
			centerX, MODE_TITLE_Y, MENU_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		if (net.IsHost()) {
			// 複数の IPv4 は2列で大きく出す。LAN・仮想アダプターのどれを使うか選べる。
			const std::string& addresses = net.GetAddresses();
			size_t begin = 0;
			int index = 0;
			while (begin < addresses.size()) {
				const size_t end = addresses.find(" / ", begin);
				const std::string ip = addresses.substr(begin, end == std::string::npos ? end : end - begin);
				Number2DDrawText(ip.c_str(), (float)SCREEN_WIDTH * (index % 2 == 0 ? 0.25f : 0.75f),
					HOST_ADDRESS_Y + (index / 2) * HOST_ADDRESS_LINE, HOST_ADDRESS_DOT, GLYPH_ALIGN_CENTER, MENU_SELECTED_COLOR);
				++index;
				if (end == std::string::npos) break;
				begin = end + 3;
			}
		}
		for (int slot = 0; slot < FIGHTER_COUNT; ++slot) {
			const float y = net.IsHost() ? HOST_PLAYER_Y + slot * HOST_PLAYER_LINE : TITLE_PLAYERS_Y + slot * TITLE_PLAYER_LINE;
			DrawPlayerTag(slot, TITLE_PLAYER_X, y, PLAYER_TAG_WIDTH);
			const int device = participants.GetDevice(slot);
			const XMFLOAT4 color = participants.IsHuman(slot) ? Fighter::GetPlayerColor(slot) : MENU_TEXT_COLOR;
			const char* label = !participants.IsHuman(slot) ? "WAIT"
				: (device == VERSUS_DEVICE_REMOTE ? "NET" : (device == ACTION_DEVICE_KEYBOARD ? "KEY" : "PAD"));
			Number2DDrawText(label, TITLE_DEVICE_X, y, MENU_HELP_DOT, GLYPH_ALIGN_LEFT, color);
			if (device >= 0 && device < ACTION_DEVICE_KEYBOARD) {
				Number2DDrawNumber(device + 1, 1, TITLE_DEVICE_NUMBER_X, y, PLAYER_TAG_WIDTH, GLYPH_ALIGN_LEFT, color);
			}
			if (participants.IsHuman(slot) || (net.IsOnline() && (net.GetMask() & (1u << slot)))) {
				Number2DDrawText(CHARACTER_DATA::Get(characters[slot]).Name, TITLE_CHARACTER_X, y,
					MENU_HELP_DOT, GLYPH_ALIGN_LEFT, color);
			}
		}
		Number2DDrawText("JOIN  O / ENTER", centerX, TITLE_JOIN_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		if (participants.GetHumanCount() > 0) {
			Number2DDrawText("1P START  O / ENTER", centerX, TITLE_START_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		}
		const GAME_RULE rule = net.IsOnline() ? net.GetRule() : m_Scene->GetRule();
		if (rule == GAME_RULE_DEBUG) {
			Number2DDrawText(TITLE_EQUIP_HELP, centerX, TITLE_EQUIP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		}
		Number2DDrawText(net.IsOnline() ? "MOVE  WASD / L STICK" : "CHARACTER  A D / DPAD LEFT RIGHT",
			centerX, TITLE_MOVE_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("ARMS  L1 R1 / CLICK", centerX, TITLE_ARMS_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("JUMP  SPACE / X", centerX, TITLE_JUMP_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("BACK  X / BACKSPACE", centerX, MENU_BACK_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		return;
	}
	if (m_Scene->GetScene() == SCENE_RESULT) {
		Number2DDrawBox({ 0.0f, 0.0f, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT }, COVER_COLOR);
		Number2DDrawText("RESULT", centerX, RESULT_Y, RESULT_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("RANK", RESULT_RANK_X, RESULT_HEADER_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("PLAYER", RESULT_PLAYER_X, RESULT_HEADER_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		Number2DDrawText("KO", RESULT_KO_X, RESULT_HEADER_Y, MENU_HELP_DOT, GLYPH_ALIGN_CENTER, TEXT_COLOR);
		const VersusCalc& versus = m_Fighters->GetVersus();
		for (int order = 0; order < versus.GetHumanCount(); ++order) {
			const int slot = versus.GetRankedSlot(order);
			const float y = RESULT_ROWS_Y + order * RESULT_ROW_GAP;
			const XMFLOAT4 color = Fighter::GetPlayerColor(slot);
			Number2DDrawNumber(versus.GetRank(slot), 1, RESULT_RANK_X, y, RESULT_DIGIT_WIDTH, GLYPH_ALIGN_CENTER, color);
			DrawPlayerTag(slot, RESULT_PLAYER_X, y, RESULT_DIGIT_WIDTH);
			Number2DDrawNumber(versus.GetScore(slot), 1, RESULT_KO_X, y, RESULT_DIGIT_WIDTH, GLYPH_ALIGN_CENTER, color);
		}
		DrawMenuItem("RETRY", RESULT_MENU_Y, m_Scene->GetCursor() == RESULT_ITEM_RETRY);
		DrawMenuItem("TITLE", RESULT_MENU_Y + MENU_LINE_GAP, m_Scene->GetCursor() == RESULT_ITEM_TITLE);
		DrawMenuHelp(RESULT_SELECT_Y, RESULT_DECIDE_Y);
	}
}

void Hud::DrawStrongestArrow(void) const
{
	if (m_StrongestCapsule == nullptr || !m_StrongestCapsule->IsActive()) return;
	const VEC3 p = m_StrongestCapsule->GetPosition();
	const XMFLOAT3 target{ p.X, p.Y + STRONGEST_ARROW_CENTER_HEIGHT, p.Z };
	XMFLOAT2 screen;
	const bool front = m_Camera->WorldToScreen(target, &screen);
	const float centerX = m_Width * 0.5f, centerY = m_Height * 0.5f;
	float dirX, dirY;
	if (front) {
		screen.x /= m_Scale;
		screen.y /= m_Scale;
		// 画面の中に見えている間は出さない。
		if (screen.x >= 0.0f && screen.x <= m_Width && screen.y >= 0.0f && screen.y <= m_Height) return;
		dirX = screen.x - centerX;
		dirY = screen.y - centerY;
	}
	else {
		// カメラの後ろ：左右だけで向きを決め、ちょうど真後ろなら下を指す。
		const XMFLOAT3 eye = m_Camera->GetPosition();
		const float yaw = m_Camera->GetYaw();
		const float side = (target.x - eye.x) * cosf(yaw) - (target.z - eye.z) * sinf(yaw);
		dirX = side;
		dirY = fabsf(side) < 0.01f ? 1.0f : 0.0f;
	}
	const float length = sqrtf(dirX * dirX + dirY * dirY);
	if (length <= 0.0f) return;
	dirX /= length;
	dirY /= length;
	// 画面の端の表示（時計・自分の % など）より内側の四角の上に置く。
	const float halfW = centerX - STRONGEST_ARROW_MARGIN, halfH = centerY - (dirY < 0.0f ? STRONGEST_ARROW_TOP : STRONGEST_ARROW_BOTTOM);
	const float scale = fminf(fabsf(dirX) > 0.0001f ? halfW / fabsf(dirX) : FLT_MAX, fabsf(dirY) > 0.0001f ? halfH / fabsf(dirY) : FLT_MAX);
	const float x = centerX + dirX * scale, y = centerY + dirY * scale;
	// 先の尖った三角（4つ目の角は先と同じ）。
	const float tipX = x + dirX * STRONGEST_ARROW_LENGTH * 0.5f, tipY = y + dirY * STRONGEST_ARROW_LENGTH * 0.5f;
	const float baseX = x - dirX * STRONGEST_ARROW_LENGTH * 0.5f, baseY = y - dirY * STRONGEST_ARROW_LENGTH * 0.5f;
	const float sideX = -dirY * STRONGEST_ARROW_WIDTH * 0.5f, sideY = dirX * STRONGEST_ARROW_WIDTH * 0.5f;
	// 裏向きの面は描かれないので、角の並びを逆にしたものも描く（向きによってどちらかが表になる）。
	const QUAD2D arrow{ { baseX + sideX, tipX, baseX - sideX, tipX }, { baseY + sideY, tipY, baseY - sideY, tipY } };
	const QUAD2D reversed{ { baseX - sideX, tipX, baseX + sideX, tipX }, { baseY - sideY, tipY, baseY + sideY, tipY } };
	Number2DDrawQuad(arrow, STRONGEST_ARROW_COLOR);
	Number2DDrawQuad(reversed, STRONGEST_ARROW_COLOR);
	// 自分からの距離（m）を矢印の内側に出す。
	const XMFLOAT3 self = m_Fighters->GetFighter(m_Slot).GetPosition();
	const float dx = p.X - self.x, dy = p.Y - self.y, dz = p.Z - self.z;
	char text[16];
	snprintf(text, sizeof(text), "%dM", static_cast<int>(sqrtf(dx * dx + dy * dy + dz * dz) + 0.5f));
	Number2DDrawText(text, x - dirX * STRONGEST_ARROW_LENGTH * 1.4f, y - dirY * STRONGEST_ARROW_LENGTH * 1.4f - STRONGEST_ARROW_TEXT_DOT * 3.5f,
		STRONGEST_ARROW_TEXT_DOT, GLYPH_ALIGN_CENTER, STRONGEST_ARROW_COLOR);
}

void Hud::Draw(void) const
{
	// 試合中のメニューを開いている間も、止まった試合の HUD は見せておく。
	if (m_Scene->GetScene() != SCENE_MATCH && m_Scene->GetScene() != SCENE_PAUSE) return;
	// 自分の画面に 1280×720 の座標を縦横同じ倍率で当てはめ、描き終わったら画面全体に戻す。
	Shader_Set2DSize(m_Width, m_Height);
	DrawScreenFlash();
	const float centerX = m_Width * 0.5f;
	const int score = m_Fighters->GetScore(m_Slot);

	for (int i = 0; i < FIGHTER_COUNT; i++) DrawFighterPercent(i);

	if (m_Match->GetState() != MATCH_STATE_FINISHED) {
		DrawReticle();
		DrawHoldGauges();
		DrawGrabPrompt();
		DrawStrongestArrow();
	}

	// 時間切れになると、ボタンを待たずにすぐ結果へ移るので、時間切れだけの画面は出さない。
	Number2DDrawText("KO", SCORE_X, HUD_LABEL_Y, MENU_HELP_DOT, GLYPH_ALIGN_LEFT, TEXT_COLOR);
	// 相手を場外にした（KO 数が増えた）瞬間は、数字を大きくして黄色く光らせる。
	const XMFLOAT4 scoreColor = m_ScorePop > 0.0f ? SCORE_POP_COLOR : TEXT_COLOR;
	Number2DDrawNumber(score, 1, SCORE_X, SCORE_Y, SCORE_DIGIT_WIDTH * (1.0f + SCORE_POP_SCALE * m_ScorePop), GLYPH_ALIGN_LEFT, scoreColor);
	// 右上：右から 余白 → 王冠 → すき間 → 「1P」。王冠の高さは「1P」の文字の高さ、上端もそろえる。
	const float selfTagHeight = SELF_PERCENT_WIDTH * 2.0f;
	const float selfCrownRight = m_Width - SELF_CROWN_MARGIN;
	DrawPlayerTag(m_Slot, GetSelfTagRight() - GetPlayerTagWidth(m_Slot, SELF_PERCENT_WIDTH) * 0.5f, HUD_LABEL_Y, SELF_PERCENT_WIDTH);
	if (ShowsCrown(m_Slot)) DrawCrown(m_Slot, selfCrownRight, HUD_LABEL_Y, selfTagHeight, GLYPH_ALIGN_RIGHT);
	DrawPercent(m_Fighters->GetPercent(m_Slot), m_Width * 0.5f, m_Height - SELF_PERCENT_BOTTOM,
		SELF_PERCENT_WIDTH, m_PercentPops[m_Slot]);

	// 残り秒数（時間切れでも 0 のまま、おおいの上に出す）
	Number2DDrawNumber(m_Match->GetRemainingSeconds(), 1, centerX, SECONDS_Y, SECONDS_DIGIT_WIDTH, GLYPH_ALIGN_CENTER, TEXT_COLOR);
	// 撃破の「KO!」とお知らせは、ほかの表示の上に重ねる（No.272）。
	DrawKoNotices();
	DrawKoBanner();
	Shader_Set2DSize((float)SCREEN_WIDTH, (float)SCREEN_HEIGHT);
}

void Hud::Initialize(const Camera& camera, const FighterManager& fighters, int slot, const Match& match, const SceneCalc& scene, const ArmManager* arms)
{
	m_Camera = &camera;
	m_Fighters = &fighters;
	m_Slot = slot;
	m_Match = &match;
	m_Scene = &scene;
	m_Arms = &arms[slot];
	static_assert(sizeof(m_GuideTexts) / sizeof(m_GuideTexts[0]) == CONTROL_GUIDE_LINE_COUNT, "hud.h の m_GuideTexts の行数をそろえる");
	for (int line = 0; line < CONTROL_GUIDE_LINE_COUNT; ++line) {
		for (int column = 0; column < 3; ++column) m_GuideTexts[line][column] = Text2DCreate(CONTROL_GUIDE_LINES[line][column]);
	}
	m_CrownImage = Text2DLoadImage(CROWN_IMAGE_FILE); // 4つの HUD で同じ画像を使う（解放は Text2DFinalize）
	Reset();
}

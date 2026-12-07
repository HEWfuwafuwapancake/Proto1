#pragma once

#include <cstdint>

/// @brief 行動の種類（PLAYER_INPUT のボタンビットの順番も兼ねる）
enum ACTION
{
	ACTION_JUMP, ///< ジャンプ
	ACTION_ARM_LEFT, ///< 左腕を使う
	ACTION_ARM_RIGHT, ///< 右腕を使う
	ACTION_RESTART, ///< やり直し
	ACTION_RUMBLE_TOGGLE, ///< 振動の切り替え
	ACTION_DECIDE, ///< 決定
	ACTION_TARGET_LEFT, ///< 左の敵への切り替え（1フレームのイベント。右スティックのはじき・マウスの素早い横振り・←。ソフトロックと、腕が許したハードロックで効く）
	ACTION_TARGET_RIGHT, ///< 右の敵への切り替え（1フレームのイベント）
	ACTION_EQUIP_HAND_LEFT, ///< 装備を切り替える手に左手を選ぶ
	ACTION_EQUIP_HAND_RIGHT, ///< 装備を切り替える手に右手を選ぶ
	ACTION_EQUIP_NEXT, ///< 選んだ手を次の腕に切り替える
	ACTION_EQUIP_PREV, ///< 選んだ手を前の腕に切り替える
	ACTION_DASH, ///< ダッシュ
	ACTION_COUNT ///< 行動の数
};

// PLAYER_INPUT::Buttons は 32 ビットなので、行動は 32 個まで。これ以上足すときは通信の形式（lockstepcalc）も変える。
static_assert(ACTION_COUNT <= 32, "行動は PLAYER_INPUT::Buttons のビット数（32）までにする");

/// @file actioncalc.h
/// @brief 入力を「行動」に変えるときの計算（キーから移動の向きを作る・複数の機器の入力をまとめる）
/// @details DirectX と Windows を使わないので、単体テスト（tests/Proto1Tests）からそのまま使える

/// @brief 2つの向き（スティック1本分）の入力
struct ACTION_AXIS
{
	float X;	///< 左右（右がプラス）
	float Y;	///< 前後・上下（前・上がプラス）
};

/// @brief 数字キーを押した瞬間の装備の直接選択（DirectX・Windows に依存しない）
struct ACTION_EQUIP_KEY
{
	int Hand; ///< 選ぶ手（左 0・右 1。入力なしは -1）
	int Number; ///< 選ぶ腕の番号（0〜ACTION_EQUIP_NUMBER_COUNT-1。入力なしは -1）
};

/// @brief 腕の選択の1段に並ぶ数（数字キー 1〜9・0）
static constexpr int ACTION_EQUIP_PAGE_SIZE = 10;
/// @brief 腕の選択の段の数（Q / E を押す回数で 1段目〜3段目）
static constexpr int ACTION_EQUIP_PAGE_COUNT = 3;
/// @brief 通信で送れる腕の番号の数（0〜29）
static constexpr int ACTION_EQUIP_NUMBER_COUNT = ACTION_EQUIP_PAGE_SIZE * ACTION_EQUIP_PAGE_COUNT;

/// @brief 選択モードの値から手を取得する
/// @param mode 選択モード（モードなし -1、ほかは 段×2＋手）
/// @return 左 0・右 1。モードなしは -1
inline int ActionCalcEquipModeHand(int mode) { return mode < 0 ? -1 : mode % 2; }
/// @brief 選択モードの値から段を取得する
/// @param mode 選択モード（モードなし -1、ほかは 段×2＋手）
/// @return 段（0〜ACTION_EQUIP_PAGE_COUNT-1）。モードなしは -1
inline int ActionCalcEquipModePage(int mode) { return mode < 0 ? -1 : mode / 2; }

/// @brief ローカルと通信で共用する1人・1フレーム分の入力（メモリーを直接送らず項目ごとに符号化する）
struct PLAYER_INPUT
{
	int16_t MoveX = 0; ///< 左右の移動（-32767〜32767）
	int16_t MoveY = 0; ///< 前後の移動（-32767〜32767）
	int16_t LookX = 0; ///< カメラの左右角（1単位＝1/4096ラジアン）
	int16_t LookY = 0; ///< カメラの上下角（1単位＝1/4096ラジアン）
	uint32_t Buttons = 0; ///< ACTION の番号のビットが1なら押下。ターゲット切り替えだけはイベント
	ACTION_EQUIP_KEY Equip = { -1, -1 }; ///< このフレームの装備の直接選択（なしは両方-1）
};

/// @brief 移動・カメラの値を通信と同じ整数へ丸める（装備の選択は呼び出し側で設定する）
PLAYER_INPUT ActionCalcPlayerInput(ACTION_AXIS move, ACTION_AXIS look, uint32_t buttons);
/// @brief 丸めた移動入力を小数に戻す
ACTION_AXIS ActionCalcPlayerMove(const PLAYER_INPUT& input);
/// @brief 丸めたカメラ入力をラジアンに戻す
ACTION_AXIS ActionCalcPlayerLook(const PLAYER_INPUT& input);
/// @brief このフレームで指定の行動のボタンビットが立っているか調べる
bool ActionCalcPlayerPress(const PLAYER_INPUT& input, ACTION action);
/// @brief 今と前の入力から押した瞬間を調べる（ターゲット切り替えのイベントは連続フレームでも有効）
bool ActionCalcPlayerTrigger(const PLAYER_INPUT& current, const PLAYER_INPUT& previous, ACTION action);
/// @brief 前から押し続けているボタンを、離すまで押していないことにする（試合の開始に押した決定でダッシュしないように）
/// @param input 今の入力。押し続けているボタンのビットを消す
/// @param held 離すまで消すボタンのビット。離したボタンのビットを消した値に書き換える
void ActionCalcMaskHeld(PLAYER_INPUT& input, uint32_t& held);

/// @brief 切り替えモードのキーと数字キーから、装備の直接選択を作る
/// @details 左のモードキーで左手、右のモードキーで右手の選択モードの1段目に入る。同じキーを押すたびに次の段へ進み、
///          最後の段の次で抜ける（両方押したら右手）。モード中に数字キーを押すと、その手の「段×10＋数字」の腕を選んでモードを抜ける。
///          モードでないときの数字キーは1段目で、Shift なしで左手・ありで右手
/// @param mode 今の選択モード（モードなし -1、ほかは 段×2＋手）。このフレームの結果に書き換える
/// @param leftMode 左手のモードキーを押した瞬間か（true：押した、false：押していない）
/// @param rightMode 右手のモードキーを押した瞬間か（true：押した、false：押していない）
/// @param number 押した瞬間の数字キーの段の中の番号（1〜9・0 のキーが 0〜9。押していなければ -1）
/// @param shift Shift を押しているか（true：押している、false：押していない）
/// @return 選んだ手と腕の番号。数字キーを押していなければ両方 -1
ACTION_EQUIP_KEY ActionCalcEquipKey(int& mode, bool leftMode, bool rightMode, int number, bool shift);

/// @brief 4つのキーから移動の向きを作る
/// @details 斜めは長さを 1 に直す（斜めだけ速くならないように）。反対のキーを同時に押すと、その向きは 0
/// @param forward 前のキーを押しているか（true：押している、false：押していない）
/// @param back 後ろのキーを押しているか（true：押している、false：押していない）
/// @param left 左のキーを押しているか（true：押している、false：押していない）
/// @param right 右のキーを押しているか（true：押している、false：押していない）
/// @return 向き（X・Y とも -1〜1、長さは 0 か 1）
ACTION_AXIS ActionCalcMoveFromKeys(bool forward, bool back, bool left, bool right);

/// @brief 向きの長さを 1 までに収める（向きは変えない）
/// @param axis 向き
/// @return 長さが 1 より長ければ長さ 1 に縮めた向き、それ以外はそのまま
ACTION_AXIS ActionCalcClampLength(ACTION_AXIS axis);

/// @brief 2つの機器の向きの入力を1つにまとめる（キーボードとパッドなど）
/// @details 長いほう（強く倒しているほう）を使う。足し合わせると、両方入れたときに速くなりすぎるため
/// @param a 1つ目の機器の向き
/// @param b 2つ目の機器の向き
/// @return 長いほうの向き（同じ長さなら a）
ACTION_AXIS ActionCalcCombineAxis(ACTION_AXIS a, ACTION_AXIS b);

/// @brief 右スティックの左右の「はじき」を見つけるための状態（倒し続けて視点を回すときは、はじきにしない）
struct ACTION_FLICK
{
	int Direction = 0; ///< 大きく倒した向き（-1：左、+1：右、0：まだ大きく倒していない）
	float Seconds = 0.0f; ///< 遊びの外へ倒してからの秒数
};

/// @brief 右スティックの左右の値を1フレーム分進め、はじき（遊びから大きく倒して、すぐ遊びへ戻す）を見つける
/// @param flick はじきの状態（フレームをまたいで持つ）
/// @param stickX 右スティックの左右（-1〜1。右がプラス）
/// @param dt 1フレームの秒数
/// @param deadzone 遊び（これ以下の大きさを「戻した」とする）
/// @param threshold これより大きく倒したら「大きく倒した」とする
/// @param maxSeconds 遊びの外へ倒してから遊びへ戻すまでの上限の秒数（これより長く倒していたら、はじきにしない）
/// @return はじいたフレームだけ向き（-1：左、+1：右）、それ以外は 0
int ActionCalcStepFlick(ACTION_FLICK& flick, float stickX, float dt, float deadzone, float threshold, float maxSeconds);

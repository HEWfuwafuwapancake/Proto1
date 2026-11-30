#pragma once

#include <string>

/// @file keyboard.h
/// @brief キーボード入力
/// @details キーは仮想キーコードで指定する（例：VK_LEFT、VK_SPACE、'W'（英字は大文字））

/// @brief キーボードの状態を読み込む（毎フレーム、Update の最初に呼ぶ）
/// @details このゲームのウィンドウが選ばれていないときは、何も押されていない扱いにする
void KeyboardUpdate(void);

/// @brief 人のキーボードを使わないかを設定する（true：使わない（KeyboardUpdate も KeyboardOnKeyDown も何も押されていない扱い）、false：使う）
/// @details --no-input・--ai-test のとき、起動時に1回だけ true にする。左右クリックもキーボードの状態で読むので一緒に止まる
void KeyboardSetBlocked(bool blocked);

/// @brief 人のキーボードを使わない設定か
/// @return 使わないなら true
bool KeyboardIsBlocked(void);

/// @brief AI テストの手順で作ったキーの状態を、このフレームの状態にする（KeyboardUpdate の代わりに呼ぶ）
/// @details ウィンドウが選ばれていなくても使う。押した瞬間は、人が押したときと同じく KeyboardIsTrigger・KeyboardGetAddressText にも出る
/// @param held 仮想キーコードごとに押しているか（256 個）
void KeyboardUpdateInjected(const bool* held);

/// @brief ウィンドウで受け取ったキーの押下を次の更新まで記憶する
/// @param key 仮想キーコード
/// @param repeat 自動リピートか（true：リピート、false：新しい押下）
void KeyboardOnKeyDown(int key, bool repeat);

/// @brief キーの状態と記憶した押下を消す（ウィンドウの非選択時）
void KeyboardReset(void);

/// @brief 指定キーを押した時点で Shift を押していたかを返す
/// @param key 仮想キーコード
/// @return Shift を押しながら押していれば true
bool KeyboardWasShiftDown(int key);

/// @brief キーを押しているか
/// @param key 仮想キーコード
/// @return 押している間ずっと true
bool KeyboardIsPress(int key);

/// @brief キーを押した瞬間か
/// @param key 仮想キーコード
/// @return 押した瞬間の1フレームだけ true
bool KeyboardIsTrigger(int key);

/// @brief キーを離した瞬間か
/// @param key 仮想キーコード
/// @return 離した瞬間の1フレームだけ true
bool KeyboardIsRelease(int key);

/// @brief 今のフレームに押した数字・ピリオド・Backspace を押した順に取得する（Backspace は '\b'）
const std::string& KeyboardGetAddressText();

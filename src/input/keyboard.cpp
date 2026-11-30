#include <Windows.h>
#include "input/keyboard.h"
#include "input/keyboardcalc.h"


static BYTE g_KeyState[256] = {};		// 今のフレームのキーの状態
static BYTE g_OldKeyState[256] = {};	// 1つ前のフレームのキーの状態
static KeyboardTriggerCalc g_Triggers[256]; // 短い押下をフレームまで保持する
static std::string g_PendingAddressText;
static std::string g_AddressText;

static bool g_Blocked = false;	// 人のキーボードを使わない（--no-input・--ai-test）

// 押したキーを記憶する（IP の入力に使う数字・ピリオド・Backspace も文字にしてためる）
static void RememberKeyDown(int key, bool repeat, bool shift)
{
	g_Triggers[key & 0xFF].Press(repeat, shift);
	if (key >= '0' && key <= '9') g_PendingAddressText += static_cast<char>(key);
	else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) g_PendingAddressText += static_cast<char>('0' + key - VK_NUMPAD0);
	else if (key == VK_OEM_PERIOD || key == VK_DECIMAL) g_PendingAddressText += '.';
	else if (key == VK_BACK) g_PendingAddressText += '\b';
}

void KeyboardSetBlocked(bool blocked)
{
	g_Blocked = blocked;
	if (blocked) KeyboardReset();
}

bool KeyboardIsBlocked(void)
{
	return g_Blocked;
}

void KeyboardOnKeyDown(int key, bool repeat)
{
	if (g_Blocked) return;	// 人のキーは記憶しない
	RememberKeyDown(key, repeat, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
}

void KeyboardReset(void)
{
	memset(g_KeyState, 0, sizeof(g_KeyState));
	memset(g_OldKeyState, 0, sizeof(g_OldKeyState));
	for (KeyboardTriggerCalc& trigger : g_Triggers) trigger.Reset();
	g_PendingAddressText.clear();
	g_AddressText.clear();
}


void KeyboardUpdate(void)
{
	// 前のフレームの状態を取っておいてから、今の状態を取得する
	memcpy(g_OldKeyState, g_KeyState, sizeof(g_KeyState));

	// このゲームのウィンドウが選ばれていないとき・人のキーボードを止めているときは、何も押されていない扱いにする
	if (g_Blocked || GetActiveWindow() == NULL || !GetKeyboardState(g_KeyState)) {
		KeyboardReset();
	}
	for (KeyboardTriggerCalc& trigger : g_Triggers) trigger.Update();
	g_AddressText.swap(g_PendingAddressText);
	g_PendingAddressText.clear();
}

void KeyboardUpdateInjected(const bool* held)
{
	memcpy(g_OldKeyState, g_KeyState, sizeof(g_KeyState));
	for (int key = 0; key < 256; ++key) {
		// 押した瞬間は、人が押したときの WM_KEYDOWN と同じように記憶する（マウスのボタンは状態の差で読むので要らない）
		const bool wasDown = (g_OldKeyState[key] & 0x80) != 0;
		if (held[key] && !wasDown && key != VK_LBUTTON && key != VK_RBUTTON) RememberKeyDown(key, false, held[VK_SHIFT]);
		g_KeyState[key] = held[key] ? 0x80 : 0;
	}
	for (KeyboardTriggerCalc& trigger : g_Triggers) trigger.Update();
	g_AddressText.swap(g_PendingAddressText);
	g_PendingAddressText.clear();
}

const std::string& KeyboardGetAddressText()
{
	return g_AddressText;
}

bool KeyboardIsPress(int key)
{
	return (g_KeyState[key & 0xFF] & 0x80) != 0;	// 最上位ビットが1なら押されている
}

bool KeyboardIsTrigger(int key)
{
	// キーボードは WM_KEYDOWN だけで押下を数える。状態取得との OR は、
	// 同じ押下が別フレームに届くと Q / E のモードを2回反転させてしまう。
	// WM_KEYDOWN が来ないマウスのボタンだけは、従来どおり状態の差で読む。
	const bool mouseButton = key == VK_LBUTTON || key == VK_RBUTTON || key == VK_MBUTTON
		|| key == VK_XBUTTON1 || key == VK_XBUTTON2;
	if (mouseButton) return ((g_KeyState[key] & ~g_OldKeyState[key]) & 0x80) != 0;
	return g_Triggers[key & 0xFF].IsTriggered();
}

bool KeyboardWasShiftDown(int key)
{
	const KeyboardTriggerCalc& trigger = g_Triggers[key & 0xFF];
	return trigger.IsTriggered() ? trigger.HadShift() : KeyboardIsPress(VK_SHIFT);
}

bool KeyboardIsRelease(int key)
{
	return ((~g_KeyState[key & 0xFF] & g_OldKeyState[key & 0xFF]) & 0x80) != 0;
}

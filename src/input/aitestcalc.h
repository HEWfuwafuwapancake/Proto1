#pragma once

#include <string>
#include <vector>

/// @file aitestcalc.h
/// @brief AI テストモード（--ai-test）の手順のファイルを読み、フレームごとの入力に変える計算（Windows 不使用）
/// @details 手順は1行に1つ（# から後ろはコメント）。上から順に実行し、wait だけがフレームを進める。
///          shot もそこでフレームを区切る（そのフレームを描いた画面を撮り、後ろの命令は次のフレームから）。
///          書き方は docs/dev/04_画面確認の方法.md の「AI テストモード」。

/// @brief 押しているかを覚えておくキーの数（仮想キーコードの 0〜255）
static constexpr int AI_TEST_KEY_COUNT = 256;

/// @brief 手順の1行の種類
enum AI_TEST_COMMAND_TYPE
{
	AI_TEST_DOWN,	///< キーを押したままにする
	AI_TEST_UP,		///< キーを離す
	AI_TEST_TAP,	///< このフレームだけキーを押す（次のフレームで離す）
	AI_TEST_MOUSE,	///< このフレームのマウスの移動量
	AI_TEST_WAIT,	///< フレームを進める
	AI_TEST_SHOT,	///< ここまでの命令でこのフレームを描き、その画面を保存する（1フレーム進む）
	AI_TEST_QUIT,	///< 終わる
};

/// @brief 手順の1行
struct AI_TEST_COMMAND
{
	AI_TEST_COMMAND_TYPE Type = AI_TEST_QUIT;	///< 種類
	int Key = 0;		///< down・up・tap のキー（仮想キーコード）
	int MouseX = 0;		///< mouse の横の移動量（カウント。右がプラス）
	int MouseY = 0;		///< mouse の縦の移動量（カウント。下がプラス）
	int Frames = 0;		///< wait のフレーム数（1 以上）
	std::string Name;	///< shot の画像の名前（拡張子なし）
};

/// @brief 1フレーム分の入力と、そのフレームでする仕事
struct AI_TEST_FRAME
{
	bool Held[AI_TEST_KEY_COUNT] = {};	///< このフレームに押しているキー（仮想キーコードで引く）
	int MouseX = 0;						///< このフレームのマウスの横の移動量（右がプラス）
	int MouseY = 0;						///< このフレームのマウスの縦の移動量（下がプラス）
	std::vector<std::string> Shots;		///< このフレームを描いたあとに保存する画像の名前
	bool Quit = false;					///< このフレームを描いたら終わるか（quit か手順の終わり）
};

/// @brief 手順のファイルを読み、1フレームずつ入力を作る
class AiTestCalc
{
public:
	/// @brief 手順の文を読む（前に読んだ手順は消す）
	/// @param text 手順のファイルの中身
	/// @param error 書き間違いがあったときの説明（何行目か・どこが違うか）
	/// @return 全部読めたら true
	bool Load(const std::string& text, std::string& error);

	/// @brief 次の1フレーム分の入力を作る（毎フレーム、Update の前に1回だけ呼ぶ）
	/// @return このフレームの入力・保存する画像・終わるか
	AI_TEST_FRAME Step();

	/// @brief 手順を最後まで実行したか（quit か手順の終わり）
	/// @return 終わっていれば true
	bool IsFinished() const { return m_Finished; }

	/// @brief キーの名前を仮想キーコードに変える（A〜Z・0〜9・SPACE・ENTER・TAB・BACK・PERIOD・SHIFT・LEFT・RIGHT・UP・DOWN・F1〜F12・LBUTTON・RBUTTON）
	/// @param name キーの名前（大文字・小文字は区別しない）
	/// @return 仮想キーコード（知らない名前は -1。ESC は終了の操作なので書けない）
	static int KeyCode(const std::string& name);

private:
	std::vector<AI_TEST_COMMAND> m_Commands;
	size_t m_Next = 0;						// 次に実行する行
	int m_WaitRemaining = 0;				// 進め終わっていない wait のフレーム数
	bool m_Held[AI_TEST_KEY_COUNT] = {};	// 押したままのキー
	std::vector<int> m_TapRelease;			// 次のフレームで離す tap のキー
	bool m_Finished = false;
};

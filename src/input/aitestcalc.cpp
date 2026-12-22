#include "input/aitestcalc.h"

#include <cctype>
#include <cstdlib>
#include <sstream>


//------------------------------------------------------------------------------
//	調整用の値
//------------------------------------------------------------------------------
static constexpr int AI_TEST_MOUSE_LIMIT = 100000;	// mouse の1行で書ける移動量の大きさ（書き間違いで視界が飛ばないように）

// 仮想キーコード（Windows.h の VK_〇〇 と同じ数字。計算のファイルなので Windows.h を使わない）
struct AI_TEST_KEY_NAME
{
	const char* Name;
	int Code;
};
static constexpr AI_TEST_KEY_NAME AI_TEST_KEY_NAMES[] = {
	{ "LBUTTON", 0x01 }, { "RBUTTON", 0x02 }, { "BACK", 0x08 }, { "TAB", 0x09 }, { "ENTER", 0x0D },
	{ "SHIFT", 0x10 }, { "SPACE", 0x20 }, { "LEFT", 0x25 }, { "UP", 0x26 }, { "RIGHT", 0x27 }, { "DOWN", 0x28 },
	{ "PGUP", 0x21 }, { "PGDN", 0x22 }, { "END", 0x23 }, { "HOME", 0x24 }, { "PERIOD", 0xBE },
};
static constexpr int AI_TEST_KEY_F1 = 0x70;	// F1（F2〜F12 は続きの番号）


static std::string ToUpper(std::string text)
{
	for (char& c : text) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
	return text;
}

// 整数だけの文字なら value に入れて true。
static bool ParseInt(const std::string& text, int& value)
{
	if (text.empty()) return false;
	char* end = nullptr;
	const long parsed = strtol(text.c_str(), &end, 10);
	if (end == nullptr || *end != '\0' || parsed < -AI_TEST_MOUSE_LIMIT || parsed > AI_TEST_MOUSE_LIMIT) return false;
	value = static_cast<int>(parsed);
	return true;
}

// 画像の名前は、ファイル名に使える英数字・-・_ だけにする（フォルダの外へ書かないように）。
static bool IsShotName(const std::string& name)
{
	if (name.empty()) return false;
	for (char c : name) {
		if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') return false;
	}
	return true;
}

int AiTestCalc::KeyCode(const std::string& name)
{
	const std::string upper = ToUpper(name);
	if (upper.size() == 1 && ((upper[0] >= 'A' && upper[0] <= 'Z') || (upper[0] >= '0' && upper[0] <= '9'))) {
		return upper[0];
	}
	for (const AI_TEST_KEY_NAME& key : AI_TEST_KEY_NAMES) {
		if (upper == key.Name) return key.Code;
	}
	if (upper.size() >= 2 && upper[0] == 'F') {
		int number = 0;
		if (ParseInt(upper.substr(1), number) && number >= 1 && number <= 12) return AI_TEST_KEY_F1 + number - 1;
	}
	return -1;
}

bool AiTestCalc::Load(const std::string& text, std::string& error)
{
	*this = AiTestCalc();
	error.clear();
	std::istringstream lines(text);
	std::string line;
	int lineNumber = 0;
	while (std::getline(lines, line)) {
		++lineNumber;
		const size_t comment = line.find('#');
		if (comment != std::string::npos) line.erase(comment);
		std::istringstream words(line);
		std::vector<std::string> word;
		for (std::string w; words >> w;) word.push_back(w);
		if (word.empty()) continue;

		const std::string name = ToUpper(word[0]);
		const std::string where = std::to_string(lineNumber) + " 行目（" + word[0] + "）：";
		AI_TEST_COMMAND command;
		bool ok = false;
		if (name == "DOWN" || name == "UP" || name == "TAP") {
			command.Type = name == "DOWN" ? AI_TEST_DOWN : name == "UP" ? AI_TEST_UP : AI_TEST_TAP;
			command.Key = word.size() == 2 ? KeyCode(word[1]) : -1;
			ok = command.Key >= 0;
			if (!ok) error = where + "キーの名前を1つ書いてください";
		}
		else if (name == "MOUSE") {
			command.Type = AI_TEST_MOUSE;
			ok = word.size() == 3 && ParseInt(word[1], command.MouseX) && ParseInt(word[2], command.MouseY);
			if (!ok) error = where + "横と縦の移動量を整数で書いてください";
		}
		else if (name == "WAIT") {
			command.Type = AI_TEST_WAIT;
			ok = word.size() == 2 && ParseInt(word[1], command.Frames) && command.Frames >= 1;
			if (!ok) error = where + "1 以上のフレーム数を書いてください";
		}
		else if (name == "SHOT") {
			command.Type = AI_TEST_SHOT;
			ok = word.size() == 2 && IsShotName(word[1]);
			if (ok) command.Name = word[1];
			else error = where + "画像の名前を英数字・-・_ で1つ書いてください";
		}
		else if (name == "QUIT") {
			command.Type = AI_TEST_QUIT;
			ok = word.size() == 1;
			if (!ok) error = where + "quit のあとには何も書きません";
		}
		else {
			error = where + "知らない命令です（down・up・tap・mouse・wait・shot・quit）";
		}
		if (!ok) {
			m_Commands.clear();
			return false;
		}
		m_Commands.push_back(command);
	}
	return true;
}

AI_TEST_FRAME AiTestCalc::Step()
{
	AI_TEST_FRAME frame;
	// 前のフレームの tap は、このフレームで離す。
	for (int key : m_TapRelease) m_Held[key] = false;
	m_TapRelease.clear();

	if (m_Finished) {
		frame.Quit = true;
	}
	else if (m_WaitRemaining > 0) {
		--m_WaitRemaining;
	}
	else {
		bool stopped = false;	// wait か quit で、このフレームの実行を止めたか
		while (m_Next < m_Commands.size() && !stopped) {
			const AI_TEST_COMMAND& command = m_Commands[m_Next++];
			switch (command.Type) {
			case AI_TEST_DOWN: m_Held[command.Key] = true; break;
			case AI_TEST_UP: m_Held[command.Key] = false; break;
			case AI_TEST_TAP: m_Held[command.Key] = true; m_TapRelease.push_back(command.Key); break;
			case AI_TEST_MOUSE: frame.MouseX += command.MouseX; frame.MouseY += command.MouseY; break;
			case AI_TEST_SHOT: frame.Shots.push_back(command.Name); stopped = true; break;	// このフレームで区切る（後ろの命令の結果が写らないように）
			case AI_TEST_WAIT: m_WaitRemaining = command.Frames - 1; stopped = true; break;	// このフレームが1つ目
			case AI_TEST_QUIT: m_Finished = true; stopped = true; break;
			}
		}
		if (!stopped) m_Finished = true;	// 手順の終わり
		frame.Quit = m_Finished;
	}
	for (int key = 0; key < AI_TEST_KEY_COUNT; ++key) frame.Held[key] = m_Held[key];
	return frame;
}

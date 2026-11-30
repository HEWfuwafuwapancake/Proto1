#include "core/errorbox.h"

#include <stdio.h>


static bool g_Silent = false;	// メッセージボックスを出さないか（AI テストモード）
static FILE* g_Log = nullptr;	// ログのファイル（開けなかったときは nullptr）


bool ErrorBoxSetLogPath(const std::string& path)
{
	g_Silent = true;
	ErrorBoxFinalize();
	if (fopen_s(&g_Log, path.c_str(), "w") != 0) g_Log = nullptr;
	return g_Log != nullptr;
}

bool ErrorBoxIsSilent(void)
{
	return g_Silent;
}

void ErrorBoxShow(HWND hWnd, const char* text, const char* title)
{
	if (!g_Silent) {
		MessageBox(hWnd, text, title, MB_OK | MB_ICONERROR);
		return;
	}
	ErrorBoxLog(std::string("エラー：") + title + "：" + text);
}

void ErrorBoxLog(const std::string& text)
{
	if (!g_Silent || g_Log == nullptr) return;
	// 改行は空白にして1行にする（ログを1行ずつ読めるように）
	std::string line = text;
	for (char& c : line) {
		if (c == '\n' || c == '\r') c = ' ';
	}
	fprintf(g_Log, "%s\n", line.c_str());
	fflush(g_Log);	// 途中で落ちても、そこまでは残す
}

void ErrorBoxFinalize(void)
{
	if (g_Log) {
		fclose(g_Log);
		g_Log = nullptr;
	}
}

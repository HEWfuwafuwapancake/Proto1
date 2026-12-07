#pragma once

#include <Windows.h>
#include <string>

/// @file errorbox.h
/// @brief エラーの知らせ方（ふだんはメッセージボックス、AI テストモードではログのファイルに書くだけ）
/// @details AI テストモードでメッセージボックスを出すと、ウィンドウが前に出て人の作業を邪魔し、テストも止まるため。

/// @brief メッセージボックスを出さず、ログのファイルに書くようにする（AI テストモードの始めに1回だけ呼ぶ）
/// @param path ログのファイルのパス（前の中身は消す）
/// @return ファイルを開けたら true（開けなくてもメッセージボックスは出さない）
bool ErrorBoxSetLogPath(const std::string& path);

/// @brief ログのファイルに書く設定か（AI テストモードか）
/// @return メッセージボックスを出さないなら true
bool ErrorBoxIsSilent(void);

/// @brief エラーを知らせる（ふだんは MessageBox、ログに書く設定ならログへ1行）
/// @param hWnd メッセージボックスの親（なければ nullptr）
/// @param text 知らせる文
/// @param title メッセージボックスの題
void ErrorBoxShow(HWND hWnd, const char* text, const char* title);

/// @brief ログに書く設定のときだけ、ログに1行書く（AI テストの記録。ふだんは何もしない）
/// @param text 書く文
void ErrorBoxLog(const std::string& text);

/// @brief ログのファイルを閉じる
void ErrorBoxFinalize(void);

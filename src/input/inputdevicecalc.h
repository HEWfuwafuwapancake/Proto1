#pragma once

/// @file inputdevicecalc.h
/// @brief 画面に出すボタンの絵を、どの機器（キーボード・パッド）のものにするかを決める計算（DirectX・Windows 不使用）
/// @details はじめは準備OKに使った機器。始めてしばらくは替えない。そのあとは、別の機器の入力が一定時間たまったら替える
///          （ちょっと触れただけの誤入力では替えない）。今の機器を使うと、たまった分は消える。

/// @brief 画面に出すボタンの絵の機器を決める
class InputDeviceCalc
{
public:
	/// @brief 始めてから、はじめの機器を替えない秒数
	static constexpr float LOCK_SECONDS = 3.0f;
	/// @brief 別の機器の入力がこの秒数ぶんたまったら替える
	static constexpr float SWITCH_SECONDS = 0.5f;

	/// @brief はじめの機器から数え直す（試合の始め）
	/// @param device はじめの機器の番号（準備OKに使った機器）
	void Reset(int device);

	/// @brief 時間を進め、このフレームに入力のあった機器を伝える
	/// @param dt 進める秒数
	/// @param activeDevice このフレームに入力のあった機器の番号（なければ -1。今の機器も入力していれば今の機器を渡す）
	void Step(float dt, int activeDevice);

	/// @brief 今の機器の番号を取得する
	int GetDevice() const { return m_Device; }

private:
	int m_Device = -1;			// 今の機器
	int m_Candidate = -1;		// 替わるかもしれない機器
	float m_CandidateSeconds = 0.0f;	// 替わるかもしれない機器の入力がたまった秒数
	float m_Elapsed = 0.0f;		// 始めてからの秒数
};

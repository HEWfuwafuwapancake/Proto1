#pragma once

#include <cmath>

/// @brief メニューのカーソル用。固定60更新で、最初はすぐに、押し続けると一定間隔で動かす。
class MenuRepeat
{
public:
	/// @brief 画面を切り替えたとき、前の操作を引き継がないようにする。
	/// @param ready false なら一度中央に戻るまで入力を受け付けない。
	void Reset(bool ready = true)
	{
		m_Ready = ready;
		m_Direction = 0;
		m_Wait = 0;
	}

	/// @brief 画面を開くときに軸が中央にあるかを判定する。
	static bool IsNeutral(float value) { return std::fabs(value) < 0.3f; }

	/// @brief 1更新につき1回呼ぶ。上下左右のうち一番強い方向へ1つ動かすときだけ true。
	bool Step(float x, float y, float threshold = 0.6f)
	{
		const bool vertical = std::fabs(y) >= std::fabs(x);
		const float value = vertical ? y : x;
		if (IsNeutral(value)) {
			Reset();
			return false;
		}
		if (std::fabs(value) <= threshold) {
			// 倒し方が浅くなったら連続移動を止める。境目の揺れで連打しない。
			m_Wait = FIRST_DELAY;
			return false;
		}
		const int direction = (vertical ? 2 : 1) * (value > 0 ? 1 : -1);
		if (m_Ready) {
			m_Ready = false;
			m_Direction = direction;
			m_Wait = FIRST_DELAY;
			return true;
		}
		if (!m_Direction) return false;
		if (direction != m_Direction) {
			// 斜め入力で軸が入れ替わっても、直後にもう1つ進めない。
			m_Direction = direction;
			m_Wait = FIRST_DELAY;
			return false;
		}
		if (--m_Wait > 0) return false;
		m_Wait = INTERVAL;
		return true;
	}

private:
	static constexpr int FIRST_DELAY = 21; // 0.35秒
	static constexpr int INTERVAL = 6; // 0.10秒
	bool m_Ready = true;
	int m_Direction = 0;
	int m_Wait = 0;
};

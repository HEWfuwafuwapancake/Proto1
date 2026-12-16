#pragma once

/// @brief タイトル曲の次の番号を返す（開始前は -1）
inline int ToyNextSong(int current, int count)
{
	return count > 0 ? (current + 1) % count : -1;
}

/// @brief 最強アームの予告・出現音を試合ごとに一度ずつ選ぶ
class ToySpawnCue
{
public:
	/// @brief このフレームで鳴らす音
	enum Kind { Silent, Warning, First, Return };

	/// @brief 残り秒数を進める（spawned が true：出現した、false：出現なし）
	Kind Step(int seconds, int threshold, bool spawned)
	{
		const bool warn = m_Previous > threshold + 5 && seconds <= threshold + 5 && seconds > threshold;
		m_Previous = seconds;
		if (spawned) {
			const Kind cue = m_Appeared ? Return : First;
			m_Appeared = true;
			return cue;
		}
		return warn && !m_Appeared ? Warning : Silent;
	}

private:
	int m_Previous = -1;
	bool m_Appeared = false;
};

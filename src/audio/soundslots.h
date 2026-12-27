#pragma once

#include <cstdint>
#include <climits>

/// @brief 効果音と背景音の枠を割り当て、前の再生番号で新しい音を止めないようにする。
class SoundSlots
{
public:
	/// @brief 通常の効果音の枠数。後ろの2枠は環境音と曲の専用。
	static constexpr int EFFECTS = 48;
	/// @brief 環境音の専用の枠。
	static constexpr int AMBIENT = EFFECTS;
	/// @brief 曲（タイトル・試合）の専用の枠。環境音と同時に鳴らせる。
	static constexpr int MUSIC = EFFECTS + 1;
	/// @brief 環境音と曲を含む枠数。
	static constexpr int COUNT = EFFECTS + 2;

	/// @brief 空きがあれば先頭の空き、なければ最も古い効果音の枠を返す。
	template<class Finished>
	int SelectEffect(Finished finished) const
	{
		int oldest = 0;
		for (int i = 0; i < EFFECTS; ++i) {
			if (!m_Order[i] || finished(i)) return i;
			if (m_Order[i] < m_Order[oldest]) oldest = i;
		}
		return oldest;
	}

	/// @brief 再生が成功した枠の新しい番号を返す。停止後も世代を覚えておく。
	int Start(int slot)
	{
		m_Order[slot] = ++m_NextOrder;
		m_Generation[slot] = (m_Generation[slot] + 1) % (INT_MAX / COUNT);
		return m_Generation[slot] * COUNT + slot;
	}

	/// @brief 枠を空け、再生番号を無効にする。
	void Release(int slot) { m_Order[slot] = 0; }

	/// @brief 有効な再生番号の枠を返す。失敗・停止済み・再利用済みなら -1。
	int Find(int handle) const
	{
		if (handle < 0) return -1;
		const int slot = handle % COUNT;
		return m_Order[slot] && m_Generation[slot] == handle / COUNT ? slot : -1;
	}

private:
	uint64_t m_NextOrder = 0;
	uint64_t m_Order[COUNT]{};
	int m_Generation[COUNT]{};
};

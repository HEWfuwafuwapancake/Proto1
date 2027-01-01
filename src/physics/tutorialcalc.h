#pragma once

/// @brief あそびかたブックで見本を出す順番
enum class TutorialStep
{
	Move, ///< 移動と視点
	Jump, ///< 空中でジャンプ
	Dash, ///< 地上または空中でダッシュ
	Attack, ///< カプセルと左右の攻撃
	Free ///< 自由に腕を試す
};

/// @brief このフレームで成功した操作。ボタンの押下だけでは攻撃成功にしない
struct TUTORIAL_ACTIONS
{
	bool Moved = false; ///< 移動した
	bool Looked = false; ///< 視点を動かした
	bool Jumped = false; ///< 空中でジャンプした
	bool Dashed = false; ///< ダッシュを開始した
	bool Tapped = false; ///< 装備した腕で単押しを受け付けた
	bool Held = false; ///< 装備した腕で長押しを発動した
	bool Hit = false; ///< ダミーにダメージを与えた
};

/// @brief 操作のお手本の進行と、最後のページに押すスタンプを記録する
class TutorialCalc
{
public:
	/// @brief 60秒の練習開始からの秒数と、このフレームの操作を取り込む
	void Step(float elapsed, const TUTORIAL_ACTIONS& actions)
	{
		m_Done.Moved |= actions.Moved;
		m_Done.Looked |= actions.Looked;
		m_Done.Jumped |= actions.Jumped;
		m_Done.Dashed |= actions.Dashed;
		m_Done.Tapped |= actions.Tapped;
		m_Done.Held |= actions.Held;
		m_Done.Hit |= actions.Hit;

		// 見本を読む時間を確保し、操作につまずいても自由練習まで進める。
		const float age = elapsed - m_Start;
		TutorialStep next = m_Step;
		switch (m_Step) {
		case TutorialStep::Move:
			if (elapsed >= MOVE_END || (age >= MOVE_MIN && m_Done.Moved && m_Done.Looked)) next = TutorialStep::Jump;
			break;
		case TutorialStep::Jump:
			if (elapsed >= JUMP_END || (age >= JUMP_MIN && m_Done.Jumped)) next = TutorialStep::Dash;
			break;
		case TutorialStep::Dash:
			if (elapsed >= DASH_END || (age >= DASH_MIN && m_Done.Dashed)) next = TutorialStep::Attack;
			break;
		case TutorialStep::Attack:
			if (elapsed >= ATTACK_END || (age >= ATTACK_MIN && m_Done.Tapped && m_Done.Held && m_Done.Hit)) next = TutorialStep::Free;
			break;
		case TutorialStep::Free: break;
		}
		if (next != m_Step) m_Start = elapsed;
		m_Step = next;
	}

	/// @brief 今までに成功した操作を取得する
	const TUTORIAL_ACTIONS& GetDone() const { return m_Done; }
	/// @brief 表示中の見本を取得する
	TutorialStep GetStep() const { return m_Step; }
	/// @brief 表示中の見本に切り替えた時刻を取得する
	float GetStart() const { return m_Start; }

private:
	// 調整用の値。お手本の最短表示秒数と、練習開始からの切り替え期限。
	static constexpr float MOVE_MIN = 3, MOVE_END = 8;
	static constexpr float JUMP_MIN = 2.4f, JUMP_END = 13;
	static constexpr float DASH_MIN = 2, DASH_END = 18;
	static constexpr float ATTACK_MIN = 3, ATTACK_END = 28;
	TUTORIAL_ACTIONS m_Done{};
	TutorialStep m_Step = TutorialStep::Move;
	float m_Start = 0;
};

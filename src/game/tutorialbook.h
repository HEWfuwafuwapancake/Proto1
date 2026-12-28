#pragma once

#include "game/arm.h"
#include "physics/tutorialcalc.h"
#include "render/pageturn.h"
#include "render/skinnedmodel.h"

/// @brief 操作練習の見開き、お手本のミオ、集めた腕のシールをまとめる
class TutorialBook
{
public:
	/// @brief お手本用モデルを借りて最初のページを開く
	/// @param keyboard 操作表示を設定する（true：キーボード、false：パッド）
	/// @param calm めくりや紙吹雪を抑える（true：抑える、false：通常）
	void Reset(const SkinnedModel& model, bool keyboard, bool calm);
	/// @brief 最初の見開きから練習場が見えるまで、試合の時計を止めておく
	bool IsOpening() const { return m_Turn < TURN_SECONDS; }
	/// @brief 見開きを進める（true：決定で今すぐめくる、false：時間でめくる）
	void UpdateOpening(float dt, bool skip);
	/// @brief カプセルで拾った腕を図鑑に記録する
	void Collect(ARM_TYPE arm);
	/// @brief 操作の成功とお手本を試合の時計に合わせて更新する
	void Update(float dt, float elapsed, const TUTORIAL_ACTIONS& actions);
	/// @brief 最後の見開きを進め、モード選択に戻るときに true を返す
	bool UpdateFinish(float dt);
	/// @brief 開始または終了の見開きを全画面で描く時間か取得する
	bool IsSpread() const { return m_Turn == 0 || m_Finish > 0; }
	/// @brief 最初か最後の見開きを描く
	void DrawSpread() const;
	/// @brief 練習中の付せんと操作見本を描く
	void DrawGuide(const ArmManager& arms) const;
	/// @brief 見開きに移る直前の練習画面を保存する
	void CaptureFinish() const;
	/// @brief 練習を始めるとき、最初の見開きをめくる
	void DrawTurn() const;
	/// @brief めくり用の画面を解放する
	void Finalize();

private:
	static constexpr float READ_SECONDS = 3.8f;
	static constexpr float TURN_SECONDS = 0.64f;
	static constexpr float FINISH_SECONDS = 3.6f;
	void Animate(float dt);
	void DrawExample(float x, float y) const;
	const SkinnedModel* m_Model = nullptr;
	SKINNED_POSE m_Pose;
	mutable PageTurn m_Page;
	TutorialCalc m_Practice;
	bool m_Keyboard = false;
	bool m_Calm = false;
	float m_Read = 0;
	float m_Turn = 0;
	float m_Finish = 0;
	float m_Age = 0;
	float m_StickerAge = 0;
	const char* m_Sticker = nullptr;
	bool m_Collected[ARM_TYPE_NONE]{};
	int m_Count = 0;
	int m_Desk = -1;
	int m_Icons[ARM_TYPE_NONE]{};
};

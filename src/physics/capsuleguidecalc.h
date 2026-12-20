#pragma once

#include "physics/capsulecalc.h"
#include <array>

/// @file capsuleguidecalc.h
/// @brief 素手の人を近くの腕カプセルへ案内する矢印の計算（どれを指すか・長さ・太さ・濃さ）
/// @details DirectX と Windows を使わないので、単体テスト（tests/Proto1Tests）からそのまま使える。
///          仕様は docs/plan/14_カプセル案内.md

/// @brief 床に描く案内の矢印1本
struct CAPSULE_GUIDE_ARROW
{
	int Type;			///< カプセルの腕の種類の番号
	float DirX;			///< 指す向きの X（水平で長さ1）
	float DirZ;			///< 指す向きの Z（水平で長さ1）
	float Length;		///< 足元から矢印の先までの長さ
	float Nearness;		///< 近さ（1：いちばん近い扱い、0：遠い。太さとアイコンの大きさに使う）
	float Distance;		///< 足元からカプセルまでの、上下も含む距離
	float Alpha;		///< 濃さ（0〜1）
};

/// @brief 案内するカプセルを選び、矢印の見え方を毎フレーム進める
class CapsuleGuideCalc
{
public:
	/// @brief 同時に指すカプセルの最大数（入れ替わりの間は、消えていく矢印の分だけ多くなる）
	static constexpr int MAX_TARGETS = 3;
	/// @brief 矢印の区画の数（棒2つと頭）
	static constexpr int SEGMENTS = 3;

	/// @brief 選んだカプセルと濃さを忘れる（試合の始め・映す人が替わったとき）
	void Reset();
	/// @brief カプセルを選び直し、濃さを進める
	/// @param feet 案内される人の足元
	/// @param eye その人のカメラの位置
	/// @param items カプセルの一覧
	/// @param visible 案内を出すかを設定する（true：出す、false：薄めて消す）
	/// @param dt 経過秒数
	void Update(const VEC3& feet, const VEC3& eye, const std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY>& items, bool visible, float dt);
	/// @brief 見えている矢印の数を取得する
	int GetCount() const { return m_Count; }
	/// @brief 見えている矢印を取得する（遠い順。順に描くと近いものが上に重なる）
	/// @param index 0〜GetCount() - 1
	const CAPSULE_GUIDE_ARROW& GetArrow(int index) const { return m_Arrows[index]; }
	/// @brief 順番に光らせる区画を求める
	/// @param seconds 経過秒数
	/// @return 光らせる区画（0：足元の側 〜 2：矢印の頭。どれも光らせない間は -1）
	static int CalcLitSegment(float seconds);

private:
	void Select(const VEC3& feet, const std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY>& items);

	/// @brief カプセルの枠ごとの、案内の状態
	struct SLOT
	{
		VEC3 Position{};		///< 覚えているカプセルの場所（同じ枠に次のカプセルが出たことを見つける）
		bool Selected = false;	///< 今指しているか
		float Fade = 0.0f;		///< 出る・消える途中の濃さ（0〜1）
	};
	SLOT m_Slots[ArmCapsuleCalc::CAPACITY];
	float m_NearFade = 1.0f; // すぐそばにカプセルがあるとき、全部の矢印を薄める割合
	CAPSULE_GUIDE_ARROW m_Arrows[ArmCapsuleCalc::CAPACITY] = {};
	int m_Count = 0;
};

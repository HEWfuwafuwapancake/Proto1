#pragma once

#include "physics/collision.h"
#include "physics/stagecalc.h"
#include "physics/vec3.h"

/// @file strongestcalc.h
/// @brief 最強アームの計算（巨大拳の通り道の当たり・突進の曲がり・衝撃の時刻・最強カプセルの出現と置き場所）
/// @details DirectX と Windows を使わないので、単体テスト（tests/Proto1Tests）からそのまま使える

/// @brief 巨大拳の通り道（輪から終点までの線のまわりの、向きのある直方体）
struct STRONGEST_FIST_PATH
{
	VEC3 Start; ///< 拳が出る所（輪の中心）
	VEC3 End; ///< 拳が着く所（狙った点）
	float HalfWidth; ///< 進む向きに対して左右それぞれの幅（m）
	float HalfHeight; ///< 線から上下それぞれの幅（m）
};

/// @brief 体のカプセルが、巨大拳の通り道の、始めから割合 reach までの部分に入っているか調べる
/// @param path 通り道
/// @param reach 拳の先が進んだ割合（0：輪の所、1：終点）
/// @param body 相手の体
/// @return 入っていれば true（体の太さの分だけ広く見る）
bool StrongestCalcInFistPath(const STRONGEST_FIST_PATH& path, float reach, const CAPSULE& body);

/// @brief 突進の向きを、入力の向きへ曲げる（始めの向きから左右 maxAngle まで）
/// @param base 突進を始めたときの水平の向き
/// @param wish 入力の水平の向き（長さ 0 なら base のまま）
/// @param maxAngle 曲げられる角度の上限（ラジアン）
/// @return 長さ1の水平の向き
VEC3 StrongestCalcSteer(const VEC3& base, const VEC3& wish, float maxAngle);

/// @brief 決まった間隔で出る衝撃のうち、before から after の間に出る数を数える
/// @param before 前のフレームまでの経過秒
/// @param after このフレームまでの経過秒
/// @param interval 衝撃の間隔（1回目は interval 秒）
/// @param count 衝撃の合計の回数
/// @return このフレームに出る衝撃の数
int StrongestCalcCountShocks(float before, float after, float interval, int count);

/// @brief 最強カプセルを置く場所を探す（中央に床があればそこ、なければ中央からいちばん近い床）
/// @param stage ステージ
/// @return 床の上面の点（床が見つからなければ中央の浮島の上面の高さ）
VEC3 StrongestCalcSpawnPoint(const STAGE& stage);

/// @brief 試合に1つだけ出る最強カプセルの出現と取得を管理する
class StrongestCapsuleCalc
{
public:
	/// @brief 残り何秒になったら出すか
	static constexpr int SPAWN_REMAINING_SECONDS = 30;
	/// @brief 試合の始めに、まだ出していない状態へ戻す
	void Reset();
	/// @brief 残り時間を見て、残り30秒になった瞬間に1回だけ出す
	/// @param stage ステージ
	/// @param remainingSeconds 画面に出す残り秒数（切り上げ）
	/// @return このフレームに出したら true
	bool Step(const STAGE& stage, int remainingSeconds);
	/// @brief 体が、出ているカプセルに触れているか調べる
	/// @param body 体
	/// @return 触れていれば true
	bool IsTouching(const CAPSULE& body) const;
	/// @brief 拾われたカプセルを消す（この試合ではもう出ない）
	void Take() { m_Active = false; }
	/// @brief 拾えるカプセルが出ているなら true を返す
	bool IsActive() const { return m_Active; }
	/// @brief カプセルの置き場所（床の上面の点）を取得する
	const VEC3& GetPosition() const { return m_Position; }

private:
	VEC3 m_Position{};
	bool m_Active = false;
	bool m_Spawned = false;
};

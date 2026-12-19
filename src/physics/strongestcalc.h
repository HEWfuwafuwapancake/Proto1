#pragma once

#include "physics/collision.h"
#include "physics/spearcalc.h"
#include "physics/stagecalc.h"
#include "physics/vec3.h"

/// @file strongestcalc.h
/// @brief 最強アームの計算（巨大拳の通り道の当たり・輪の位置・叩きつけの衝撃波・最強カプセルの出現と置き場所）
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

/// @brief 向きを、入力の向きへ曲げる（始めの向きから左右 maxAngle まで。maxAngle 0 なら水平にならすだけ）
/// @param base 始めの水平の向き
/// @param wish 入力の水平の向き（長さ 0 なら base のまま）
/// @param maxAngle 曲げられる角度の上限（ラジアン）
/// @return 長さ1の水平の向き
VEC3 StrongestCalcSteer(const VEC3& base, const VEC3& wish, float maxAngle);

/// @brief 押した手と同じ側の後ろにある、異空間の輪の中心を求める
/// @param feet 足元
/// @param forward 体の水平の向き（長さ1）
/// @param hand 押した手（左 0・右 1）
/// @param side 足元から横（押した手の側）へのずれ（m）
/// @param back 足元から後ろへのずれ（m）
/// @param up 足元からの高さ（m）
/// @return 輪の中心
VEC3 StrongestCalcRingCenter(const VEC3& feet, const VEC3& forward, int hand, float side, float back, float up);

/// @brief 巨大拳の終点を求める（相手との距離にかかわらず、足元から水平に reach・上へ up の点）
/// @param feet 使用者の足元
/// @param direction 狙う向き（水平の成分だけを使う）
/// @param reach 水平のリーチ（m）
/// @param up 足元からの高さ（m）
/// @return 拳の終点
VEC3 StrongestCalcFistEnd(const VEC3& feet, const VEC3& direction, float reach, float up);

/// @brief 今の位置から真下へ急降下したときに乗る足場を求める（実際の急降下と同じ計算で調べる）
/// @param stage ステージ
/// @param feet 今の足元
/// @param landing 足場があったときに、乗る点を書き込む先
/// @return 場外に出る前に乗れる足場があれば true
bool StrongestCalcDiveLanding(const STAGE& stage, const VEC3& feet, VEC3& landing);

/// @brief 叩きつけの衝撃波が、このフレームに相手を通過したか調べる（水平距離だけを見る。跳んでいればよけられる）
/// @param center 叩きつけた地点
/// @param before 前のフレームの波の半径（m）
/// @param after このフレームの波の半径（m）
/// @param previousFeet 相手の前のフレームの足元（波へ向かって走る相手も通り抜けないように使う）
/// @param feet 相手の今の足元
/// @param onGround 相手が足場に立っているかを設定する（true：立っている、false：空中）
/// @return 波の先が相手を通過し、相手が足場に立っていれば true
bool StrongestCalcWaveReaches(const VEC3& center, float before, float after, const VEC3& previousFeet, const VEC3& feet, bool onGround);

/// @brief 衝撃波がフィールド全体に届く半径を求める（叩きつけた地点から、ステージのいちばん遠い角まで）
/// @param stage ステージ
/// @param center 叩きつけた地点
/// @return 半径（m）
float StrongestCalcWaveMaxRadius(const STAGE& stage, const VEC3& center);

/// @brief 最強カプセルを置く場所を探す（中央に床があればそこ、なければ中央からいちばん近い床）
/// @param stage ステージ
/// @return 床の上面の点（床が見つからなければ中央の浮島の上面の高さ）
VEC3 StrongestCalcSpawnPoint(const STAGE& stage);

/// @brief 試合に1つだけ出る最強カプセルの出現と取得を管理する
class StrongestCapsuleCalc
{
public:
	/// @brief 残り何秒になったら出すか
	static constexpr int SPAWN_REMAINING_SECONDS = 60;
	/// @brief 初出現だけ試合を止める。同期したフレームごとに呼び、停止中は true を返す
	bool StepIntro(const STAGE& stage, int remainingSeconds);
	/// @brief 初出現中のコマ番号（通常時は0）
	int GetIntroFrame() const { return m_IntroFrame <= INTRO_FRAMES ? m_IntroFrame : 0; }
	/// @brief 試合を止める長さ（60fps）
	static constexpr int INTRO_FRAMES = 90;
	/// @brief 試合の始めに、まだ出していない状態へ戻す
	void Reset();
	/// @brief 残り60秒からは、カプセルが出ておらず、誰も最強アームを持っていなければ出す（いつも1個だけ）
	/// @param stage ステージ
	/// @param remainingSeconds 画面に出す残り秒数（切り上げ）
	/// @param held 誰かが最強アームを持っているかを設定する（true：持っている人がいるので出さない、false：いない）
	/// @return このフレームに出したら true（持ち主がやられて外れたときも、もう一度 true になる）
	bool Step(const STAGE& stage, int remainingSeconds, bool held);
	/// @brief 体が、出ているカプセルに触れているか調べる
	/// @param body 体
	/// @return 触れていれば true
	bool IsTouching(const CAPSULE& body) const;
	/// @brief 拾われたカプセルを消す（持ち主から外れるまで出ない）
	void Take() { m_Active = false; }
	/// @brief 拾えるカプセルが出ているなら true を返す
	bool IsActive() const { return m_Active; }
	/// @brief カプセルの置き場所（床の上面の点）を取得する
	const VEC3& GetPosition() const { return m_Position; }

private:
	int m_IntroFrame = 0;
	VEC3 m_Position{};
	bool m_Active = false;
};

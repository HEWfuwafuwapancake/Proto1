#pragma once

#include "physics/collision.h"
#include "physics/spearcalc.h"
#include "physics/stagecalc.h"
#include "physics/vec3.h"

/// @file strongestcalc.h
/// @brief 最強アームの計算（巨大拳の通り道の当たり・輪の位置・叩きつけの衝撃波・最強カプセルの出現と置き場所）
/// @details DirectX と Windows を使わないので、単体テスト（tests/Proto1Tests）からそのまま使える

/// @brief 巨大拳の通り道（輪から終点へ進む拳の球と、輪から拳までの腕のカプセル）
struct STRONGEST_FIST_PATH
{
	VEC3 Start; ///< 拳が出る所（輪の中心）
	VEC3 End; ///< 拳が着く所（狙った点）
	float FistRadius; ///< 拳の球の半径（m）
	float ArmRadius; ///< 輪から拳までの腕の半径（m）
};

/// @brief 巨大拳の通り道の、割合 rate の所にある拳の中心を求める
/// @param path 通り道
/// @param rate 拳が進んだ割合（0：輪の所、1：終点）
/// @return 拳の中心
VEC3 StrongestCalcFistPoint(const STRONGEST_FIST_PATH& path, float rate);

/// @brief 拳が1フレームに通った所のカプセルを求める（速い拳がすり抜けないよう、前の位置からつなぐ）
/// @param path 通り道
/// @param before 前のフレームに拳が進んだ割合
/// @param reach 今のフレームに拳が進んだ割合
/// @return 拳の当たり
CAPSULE StrongestCalcFistCapsule(const STRONGEST_FIST_PATH& path, float before, float reach);

/// @brief 輪から今の拳までの、腕のカプセルを求める
/// @param path 通り道
/// @param reach 今のフレームに拳が進んだ割合
/// @return 腕の当たり
CAPSULE StrongestCalcArmCapsule(const STRONGEST_FIST_PATH& path, float reach);

/// @brief 体のカプセルが、巨大拳の拳か腕のどちらかに触れているか調べる
/// @param path 通り道
/// @param before 前のフレームに拳が進んだ割合（0：輪の所、1：終点）
/// @param reach 今のフレームに拳が進んだ割合
/// @param body 相手の体
/// @return 触れていれば true（両方に触れていても1回の当たりとして返す）
bool StrongestCalcHitsFist(const STRONGEST_FIST_PATH& path, float before, float reach, const CAPSULE& body);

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

/// @brief 長押しの跳躍（始点から狙った足元へ、決めた時間で着く放物線）と、今の進み具合
struct STRONGEST_LEAP
{
	VEC3 Feet{}; ///< 今の足元
	VEC3 Velocity{}; ///< 跳び始めの速度（m/秒。水平の速さは最後まで変わらない）
	float Gravity = 0.0f; ///< 重力（m/秒²。決めた時間で着くように跳躍ごとに決める）
	float Seconds = 0.0f; ///< 狙った足元に着くまでの秒
	float Time = 0.0f; ///< 跳んでからの秒
};

/// @brief 長押しの跳躍の予測（構えの間のガイドと、着地の時刻に使う）
struct STRONGEST_LEAP_GUIDE
{
	static constexpr int DOT_COUNT = 30; ///< 軌道に並べる点の数
	static constexpr int GHOST_COUNT = 3; ///< 途中の姿を見せる数
	VEC3 Dots[DOT_COUNT]{}; ///< 軌道の長さを等分した点（始点と着地点は含まない）
	VEC3 Ghosts[GHOST_COUNT]{}; ///< 軌道の長さを5等分した 2/5・3/5・4/5 の足元
	VEC3 Landing{}; ///< 着地する足元（場外に出るときは、出た所）
	float Seconds = 0.0f; ///< 着地するか場外に出るまでの秒
	bool Landed = false; ///< 場外に出る前に足場に着くなら true
};

/// @brief 狙った相手へ跳ぶとき、自分の体が着地する足元を決める
/// @details 相手が空中なら真下の床、真下に床がなければステージの中央へ向かって最初に見つかる床を狙う。
///          そこから standoff だけ手前に同じくらいの高さの床があれば手前へ、なければ狙った床そのものへ着地する
/// @param stage ステージ
/// @param feet 自分の足元
/// @param target 相手の足元
/// @param standoff 狙う点の手前に空ける水平の距離（拳が足元から前に出る距離。これより近ければ今の場所に着地する）
/// @param landing 決まったときに、自分が着地する足元を書き込む先
/// @param aim 決まったときに、狙う床の点を書き込む先
/// @return 狙える床があれば true
bool StrongestCalcLeapLanding(const STAGE& stage, const VEC3& feet, const VEC3& target, float standoff, VEC3& landing, VEC3& aim);

/// @brief 足元から landing へ跳ぶ放物線を作る（必ず決めた高さまでは上がり、軌道に沿った平均の速さを一定にする）
/// @param feet 跳び始めの足元
/// @param landing 着地する足元
/// @return 跳び始めの状態
STRONGEST_LEAP StrongestCalcPlanLeap(const VEC3& feet, const VEC3& landing);

/// @brief 水平の向きへ、決まった距離だけ跳ぶ放物線を作る（場外からと、狙う相手がいないとき）
/// @param feet 跳び始めの足元
/// @param direction 跳ぶ水平の向き（長さ1）
/// @return 跳び始めの状態
STRONGEST_LEAP StrongestCalcFixedLeap(const VEC3& feet, const VEC3& direction);

/// @brief 跳躍を1フレーム進める（壁に止められた分は取り戻さず、その下の床に着く）
/// @param leap 跳躍の状態（足元と秒を進める）
/// @param stage ステージ
/// @param dt 1フレームの秒数
/// @return 移動中・着地・場外のどれか（着地したら Impact に足元を入れる）
SPEAR_FLIGHT_STEP StrongestCalcStepLeap(STRONGEST_LEAP& leap, const STAGE& stage, float dt);

/// @brief 今の跳躍の速度を求める
/// @param leap 跳躍の状態
/// @return 速度（m/秒）
VEC3 StrongestCalcLeapVelocity(const STRONGEST_LEAP& leap);

/// @brief 実際の移動と同じ計算で、跳躍の軌道と着地を予測する
/// @param leap 跳び始めの状態
/// @param stage ステージ
/// @param dt 1フレームの秒数
/// @return 予測した軌道
STRONGEST_LEAP_GUIDE StrongestCalcPredictLeap(const STRONGEST_LEAP& leap, const STAGE& stage, float dt);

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

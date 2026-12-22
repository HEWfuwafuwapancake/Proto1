#pragma once

#include "physics/armphasecalc.h"
#include "physics/combocalc.h"
#include "physics/tentaclecalc.h"

/// @file spearcalc.h
/// @brief 槍の3段連撃・跳躍・急降下と着地予測の計算（DirectX・Windows なし）

/// @brief 単押し1段の段階
enum SPEAR_THRUST_PHASE
{
	SPEAR_THRUST_WINDUP, ///< 発生前の踏み込み・切り返し
	SPEAR_THRUST_STRIKE, ///< 当たりを調べる時間
	SPEAR_THRUST_RECOVER, ///< 攻撃の後の硬直
	SPEAR_THRUST_PHASE_COUNT, ///< 段階の数
};

/// @brief 突きのダメージ・吹っ飛ばしの強さ
struct SPEAR_THRUST_HIT
{
	float Damage = 0.0f; ///< 足すダメージ（%）
	float Power = 0.0f; ///< 吹っ飛ばしの強さ
	bool Tip = false; ///< 穂先の当たりなら true
	float Up = 0.0f; ///< 吹っ飛ばす水平の単位方向へ足す上向きの量
};

/// @brief 片手の3段連撃と、段ごとの相手への当たりを管理する
class SpearThrustCalc
{
public:
	static constexpr int STAGE_COUNT = 3; ///< 連撃の段数
	static constexpr float REACH = 3.2f; ///< 肩から正面への射程
	static constexpr float RADIUS = 0.4f; ///< 突きの当たり判定の半径
	static constexpr float TIP_START = 2.2f; ///< 肩から体の手前までこの距離以上なら穂先

	/// @brief 連撃の段と当たりの記録を待機状態に戻す
	void Reset();
	/// @brief 受け付けた単押しでその手の次の段を始める
	/// @param grounded 技を選ぶ（true：地上の連撃、false：空中の単発）
	void Start(bool grounded = true);
	/// @brief 今の突きから次段へつなぐ受付を閉じる
	void BreakCombo();
	/// @brief 今の攻撃と次段の受付時間を進める
	ARM_PHASE_STEP Step(float dt);
	/// @brief 待機中、または1・2段目の硬直で次段を受け付けられるなら true
	bool CanTakeTap() const;
	/// @brief 突きの線と相手の体が触れたとき、段内で初めてなら強さを書き込んで true を返す
	bool TryContact(int target, const VEC3& origin, const VEC3& direction, const CAPSULE& body, SPEAR_THRUST_HIT& hit);
	/// @brief 今の段の強さを、体の手前への距離で手元と穂先に分ける
	SPEAR_THRUST_HIT GetHit(const VEC3& origin, const VEC3& direction, const CAPSULE& body) const;
	/// @brief 今の段の穂先のダメージを取得する（柱への攻撃用）
	float GetTipDamage() const;
	/// @brief 発生・攻撃・硬直のどれかが進行中なら true
	bool IsActive() const { return !m_Phase.IsIdle(); }
	/// @brief 最終段なら true
	bool IsFinal() const { return !m_Aerial && m_Stage == STAGE_COUNT - 1; }
	/// @brief 空中で始めた単発攻撃なら true
	bool IsAerial() const { return m_Aerial; }
	/// @brief 今の段を取得する（0 が1段目）
	int GetStage() const { return m_Stage; }
	/// @brief 今の発生・攻撃・硬直の段階を取得する（待機は -1）
	int GetPhase() const { return m_Phase.GetPhase(); }
	/// @brief 今の段階で経過した秒数を取得する
	float GetTime() const { return m_Phase.GetTime(); }
	/// @brief 今の段の発生・攻撃・硬直の秒数を取得する
	const float* GetSeconds() const;

private:
	ArmPhaseCalc m_Phase;
	ComboCalc m_Combo;
	HitRecord m_Contacts;
	int m_Stage = 0;
	bool m_Aerial = false;
	bool m_ContinueCombo = false;
};

/// @brief 穂先付近に相手が入ったので踏み込みを止めるなら true
bool SpearCalcShouldStopLunge(const VEC3& origin, const VEC3& direction, const TENTACLE_TARGET* targets, int count);

/// @brief 跳躍の1フレームに起きたこと
enum class SPEAR_FLIGHT_EVENT
{
	Moving, ///< 空中を移動中
	Landed, ///< 再入力せず自然に着地
	Impact, ///< 急降下で敵か地面に接触
	RingOut, ///< 着地・接触せず場外に出た
};

/// @brief 跳躍中の足元・速度と急降下の状態
struct SPEAR_FLIGHT
{
	VEC3 Feet{}; ///< 足元の位置
	VEC3 Velocity{}; ///< 1秒あたりの速度
	bool Diving = false; ///< 急降下中なら true
	float Speed = 1.0f; ///< 跳躍の速さの倍率（軌道は変えずに、この倍の速さで進む。急降下には効かない）
};

/// @brief 跳躍を1フレーム進めた結果
struct SPEAR_FLIGHT_STEP
{
	SPEAR_FLIGHT_EVENT Event = SPEAR_FLIGHT_EVENT::Moving; ///< このフレームの移動の結果
	bool OnGround = false; ///< 足元が地面に着いた場合は true
	VEC3 Impact{}; ///< 急降下の接触点（地面か敵）
};

/// @brief 槍の跳躍の着地予測
struct SPEAR_PREVIEW
{
	static constexpr int POINT_MAX = 76; ///< 軌道を描く点の最大数
	VEC3 Points[POINT_MAX]{}; ///< 始点から着地か場外までの点
	int Count = 0; ///< Points のうち使う点の数
	bool Landed = false; ///< 場外に出る前に足場に着くなら true
};

/// @brief 足元を始点に、水平の照準方向へ跳ぶ状態を作る
/// @param feet 足元の位置
/// @param direction 跳ぶ向き（水平の成分だけを使う）
/// @param speed 速さの倍率（初速を speed 倍・重力を speed² 倍にして、同じ軌道を速く進む）
SPEAR_FLIGHT SpearCalcStartFlight(const VEC3& feet, const VEC3& direction, float speed = 1.0f);

/// @brief 跳躍をその場からの急降下に切り替える
void SpearCalcStartDive(SPEAR_FLIGHT& flight);

/// @brief 地形に沿って跳躍を進め、急降下中は敵と地面のうち最初に触れたところを返す
/// @param flight 移動前後の足元・速度・急降下の状態
/// @param stage 地形
/// @param dt 1フレームの秒数
/// @param body 移動前の体（急降下中の敵との接触に使う）
/// @param targets 相手の並び（Available が false の相手は見ない）
/// @param count 相手の数
SPEAR_FLIGHT_STEP SpearCalcStepFlight(SPEAR_FLIGHT& flight, const STAGE& stage, float dt,
	const CAPSULE& body = {}, const TENTACLE_TARGET* targets = nullptr, int count = 0);

/// @brief 実移動と同じ計算で急降下しないときの軌道と着地を予測する
/// @param speed 跳躍の速さの倍率（SpearCalcStartFlight と同じ値を渡す）
SPEAR_PREVIEW SpearCalcPredictFlight(const STAGE& stage, const VEC3& feet, const VEC3& direction, float dt, float speed = 1.0f);

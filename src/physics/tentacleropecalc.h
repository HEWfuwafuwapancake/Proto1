#pragma once
#include "physics/vec3.h"

/// @file tentacleropecalc.h
/// @brief 触腕の節をつないだ重い鎖の物理（重力・勢い・揺れの減り方・空気抵抗・節の長さ・つなぎ目の曲がる上限・体へのめり込み防止）
/// @details 描画だけに使い、当たり判定やオンラインの同期には使わない。
///          1フレームを細かく分けて計算し、節の長さは両側の点を引っぱり合わせる（根元＝肩は固定）。
///          最初の節は上腕で、人の肩の可動域（上半身の向きが基準。前・後ろ・外・内で別の角度）の中で振れる。
///          DirectX と Windows を使わないので、単体テスト（tests/Proto1Tests）からそのまま使える

/// @brief 鎖の物理の調整用の値
struct TENTACLE_ROPE_PARAMS
{
	float Gravity = 14.0f; ///< 重力（大きいほど重く速く振れる）
	float Damping = 2.5f; ///< 根元に対する揺れが1秒で減る割合（体と一緒に動く分は減らさない）
	float AirDrag = 0.3f; ///< 空気抵抗（1秒あたりに速さを減らす割合。走ったとき後ろへなびく強さ）
	float BodyFollow = 0.0f; ///< 根元の速さの変化のうち、腕がそのまま一緒に受ける割合（0〜1。大きいほど走り出し・急停止で振られにくい）
	float MaxBend = 0.25f; ///< 途中の節のつなぎ目が曲がる角度の上限（ラジアン）
	float MaxElbowBend = 1.05f; ///< 上腕（根元の節）から次の節が曲がる角度の上限（ラジアン。広め）
	float MaxTipBend = 0.35f; ///< 先っぽのつなぎ目が曲がる角度の上限（ラジアン）
	float ShoulderForward = 3.14f; ///< 肩の可動域：真下の向きから前へ振れる角度（ラジアン）
	float ShoulderBack = 0.87f; ///< 肩の可動域：真下の向きから後ろへ振れる角度（ラジアン）
	float ShoulderOutward = 3.14f; ///< 肩の可動域：真下の向きから体の外へ振れる角度（ラジアン）
	float ShoulderInward = 0.26f; ///< 肩の可動域：真下の向きから体の内へ振れる角度（ラジアン）
	VEC3 BodyUp{ 0.0f, 1.0f, 0.0f }; ///< 上半身の上の単位方向（肩の可動域の基準）
	VEC3 BodyForward{ 0.0f, 0.0f, 1.0f }; ///< 上半身の前の単位方向（BodyUp と直交させる）
	VEC3 BodyOutward{ 1.0f, 0.0f, 0.0f }; ///< この腕の、体の外の単位方向（BodyUp・BodyForward と直交させる）
	int Substeps = 4; ///< 1フレームを分ける数（1 以上）
	int Iterations = 3; ///< 1回あたりに節の長さ・曲がりを合わせる回数（1 以上）
	VEC3 BodyBottom{}; ///< めり込ませない体の円柱の下端
	VEC3 BodyTop{}; ///< めり込ませない体の円柱の上端
	float BodyRadius = 0.0f; ///< めり込ませない体の半径（0 以下なら体を見ない。肩から出る最初の節は見ない）
};

/// @brief 根元を固定した節の鎖（触腕1本分）
class TentacleRopeCalc
{
public:
	/// @brief 鎖の点の数の上限（根元を含む）
	static constexpr int MAX_POINTS = 16;

	/// @brief 根元から指定方向へまっすぐ並べ、止まった状態にする
	/// @param anchor 根元（付け根の下端）
	/// @param direction 並べる単位方向
	/// @param lengths 根元から先へ順に並べた節の長さ
	/// @param count 節の数（MAX_POINTS - 1 までに制限する）
	void Reset(const VEC3& anchor, const VEC3& direction, const float* lengths, int count);
	/// @brief 根元を動かして1フレーム進める（dt が 0 以下なら根元だけ動かす）
	/// @param anchor 今の根元
	/// @param params 調整用の値
	/// @param dt 1フレームの秒数
	void Step(const VEC3& anchor, const TENTACLE_ROPE_PARAMS& params, float dt);
	/// @brief 根元を含む点の数を取得する（Reset 前は 0）
	int GetPointCount() const { return m_Count > 0 ? m_Count + 1 : 0; }
	/// @brief 点の位置を取得する（0 が根元。範囲外は根元か先）
	VEC3 GetPoint(int index) const;
	/// @brief 根元から先までの長さの割合（0〜1）の位置を、鎖の点を全部なめらかに通る曲線（Catmull-Rom）の上で求める
	VEC3 GetPointAt(float ratio) const;

private:
	void SolveLink(int index);
	void LimitBend(int index, const VEC3& previousDirection, float maxBend);
	void LimitShoulder(const TENTACLE_ROPE_PARAMS& params);
	void MovePoint(int index, const VEC3& position);
	void PushOutOfBody(int index, const TENTACLE_ROPE_PARAMS& params);

	VEC3 m_Points[MAX_POINTS] = {};
	VEC3 m_Previous[MAX_POINTS] = {};
	float m_Lengths[MAX_POINTS] = {};
	VEC3 m_AnchorVelocity = {}; // 前のフレームの根元の速さ（m/秒）
	float m_Total = 0.0f;
	int m_Count = 0;
};

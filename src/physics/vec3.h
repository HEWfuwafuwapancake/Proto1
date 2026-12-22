#pragma once

#include <math.h>

/// @file vec3.h
/// @brief 3D の点・向き（ベクトル）と、その小さな計算（足す・引く・掛ける・内積・長さ）
/// @details DirectX を使わないので、src/physics の計算と単体テスト（tests/Proto1Tests）からそのまま使える

/// @brief 3D の点・向き
struct VEC3
{
	float X;	///< X（右がプラス）
	float Y;	///< Y（上がプラス）
	float Z;	///< Z（奥がプラス）
};

/// @brief 2つのベクトルを足す
/// @param a 1つ目
/// @param b 2つ目
/// @return a + b
inline VEC3 Vec3Add(const VEC3& a, const VEC3& b)
{
	return { a.X + b.X, a.Y + b.Y, a.Z + b.Z };
}

/// @brief ベクトルを引く
/// @param a 引かれる方
/// @param b 引く方
/// @return a - b（b から a へ向かう向き）
inline VEC3 Vec3Sub(const VEC3& a, const VEC3& b)
{
	return { a.X - b.X, a.Y - b.Y, a.Z - b.Z };
}

/// @brief ベクトルを何倍かする
/// @param v ベクトル
/// @param s 倍率
/// @return v × s
inline VEC3 Vec3Scale(const VEC3& v, float s)
{
	return { v.X * s, v.Y * s, v.Z * s };
}

/// @brief 内積
/// @param a 1つ目
/// @param b 2つ目
/// @return a・b（同じ向きならプラス、直角なら 0、反対向きならマイナス）
inline float Vec3Dot(const VEC3& a, const VEC3& b)
{
	return a.X * b.X + a.Y * b.Y + a.Z * b.Z;
}

/// @brief 長さの2乗（比べるだけなら平方根がいらないので速い）
/// @param v ベクトル
/// @return 長さの2乗
inline float Vec3LengthSq(const VEC3& v)
{
	return Vec3Dot(v, v);
}

/// @brief 長さ
/// @param v ベクトル
/// @return 長さ
inline float Vec3Length(const VEC3& v)
{
	return sqrtf(Vec3LengthSq(v));
}

/// @brief 並んだ点を全部なめらかに通る曲線（Catmull-Rom）で、p1 から p2 の間の点を求める
/// @details 区間の長さが違ってもよい形。点の上の向きは、前後の点の差を区間の長さの割合で分けて決める。
///          点がまっすぐ並んでいれば、長さが違っても直線の上を等しい速さで進む
/// @param p0 p1 の1つ前の点（l0 が 0 以下なら使わない）
/// @param p1 区間の始めの点（t = 0）
/// @param p2 区間の終わりの点（t = 1）
/// @param p3 p2 の1つ先の点（l2 が 0 以下なら使わない）
/// @param l0 p0 から p1 までの長さ（0 以下なら p1 が端）
/// @param l1 p1 から p2 までの長さ
/// @param l2 p2 から p3 までの長さ（0 以下なら p2 が端）
/// @param t 区間の中の割合（0〜1）
/// @return 曲線の上の点
inline VEC3 Vec3CatmullRom(const VEC3& p0, const VEC3& p1, const VEC3& p2, const VEC3& p3,
	float l0, float l1, float l2, float t)
{
	const VEC3 chord = Vec3Sub(p2, p1);
	const VEC3 m1 = l0 > 0.0f ? Vec3Scale(Vec3Sub(p2, p0), l1 / (l0 + l1)) : chord;
	const VEC3 m2 = l2 > 0.0f ? Vec3Scale(Vec3Sub(p3, p1), l1 / (l1 + l2)) : chord;
	const float t2 = t * t;
	const float t3 = t2 * t;
	return Vec3Add(Vec3Add(Vec3Scale(p1, 2.0f * t3 - 3.0f * t2 + 1.0f), Vec3Scale(m1, t3 - 2.0f * t2 + t)),
		Vec3Add(Vec3Scale(p2, -2.0f * t3 + 3.0f * t2), Vec3Scale(m2, t3 - t2)));
}

#pragma once

#include "physics/vec3.h"

/// @brief 何が起きたかを形で伝える演出
enum TOY_KIND
{
	TOY_DAMAGE, ///< 被弾した人の△
	TOY_OUT, ///< 場外位置の×
	TOY_BREAK, ///< 壊れた腕の□
	TOY_SCORE, ///< 得点した人の☆
	TOY_DUST, ///< 地面から上へ瞬間的に散る○（当たりと見間違えないよう、横へ広げず短い時間で消す）
	TOY_DUST_RING, ///< 水平な円周の上から、上へ瞬間的に散る○（数は TOY_DUST の2倍）
	TOY_GIMMICK, ///< 足元の白い＝
	TOY_CAPSULE, ///< カプセル出現時の六角形
	TOY_PICKUP, ///< 取得した人へ集まる六角形
	TOY_COUNT ///< 種類の数
};

/// @brief 図形1個の見え方（カメラに正対した面での値）
struct TOY_POSE
{
	float X; ///< 右への距離
	float Y; ///< 上への距離
	float Size; ///< 一辺の長さ
	float Angle; ///< 回転角（ラジアン）
	float Alpha; ///< 不透明度
};

/// @brief 同時に出す図形の最大数
constexpr int TOY_MAX_PIECES = 20;
/// @brief TOY_DUST_RING の○が出る円の半径
constexpr float TOY_DUST_RING_RADIUS = 3.0f;
/// @brief 1回の演出で出す図形の数
int ToyCalcCount(TOY_KIND kind);
/// @brief 消えるまでの秒数
float ToyCalcLife(TOY_KIND kind);
/// @brief 発生からの秒数と粒の番号から、図形の位置・大きさ・向き・濃さを求める
TOY_POSE ToyCalcPose(TOY_KIND kind, int piece, float seconds);
/// @brief 図形ごとに、発生位置から水平にずらす量を求める（ワールド座標。TOY_DUST_RING だけが円周に並び、ほかは 0）
VEC3 ToyCalcOffset(TOY_KIND kind, int piece);

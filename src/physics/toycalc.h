#pragma once

/// @brief 何が起きたかを形で伝える演出
enum TOY_KIND
{
	TOY_DAMAGE, ///< 被弾した人の△
	TOY_OUT, ///< 場外位置の×
	TOY_BREAK, ///< 壊れた腕の□
	TOY_SCORE, ///< 得点した人の☆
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
constexpr int TOY_MAX_PIECES = 13;
/// @brief 1回の演出で出す図形の数
int ToyCalcCount(TOY_KIND kind);
/// @brief 消えるまでの秒数
float ToyCalcLife(TOY_KIND kind);
/// @brief 発生からの秒数と粒の番号から、図形の位置・大きさ・向き・濃さを求める
TOY_POSE ToyCalcPose(TOY_KIND kind, int piece, float seconds);

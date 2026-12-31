#pragma once
#include "render/animcalc.h"
#include <string>
#include <vector>

/// @file rigcalc.h
/// @brief 部品の親子の動きを記録した .rig.bin（tools/maya/export_strongest.py が書く）の読み取りと、姿勢の計算（DirectX を使わない）

/// @brief 動く部品1つ
struct RIG_NODE
{
	std::string Name; ///< 部品の名前（Maya のノードの名前）
	int Parent = -1; ///< 親の番号（親は必ず前に並ぶ。いちばん上は -1）
	ANIM_TRANSFORM BindPose; ///< クリップを使わないときの、親に対する姿勢
};

/// @brief 頂点1つ（部品の座標系で持つ）
struct RIG_VERTEX
{
	float Position[3]; ///< 位置
	float Normal[3]; ///< 法線
	unsigned Node; ///< いっしょに動く部品の番号
	float Paint[3]; ///< 固有色
	float Surface[3]; ///< 金属・使わない（0）・発光の強さ
};

/// @brief 一定の間隔で全部品の姿勢を並べたクリップ
struct RIG_CLIP
{
	std::string Name; ///< クリップの名前
	float FramesPerSecond = 60.0f; ///< 1秒のコマ数
	std::vector<ANIM_TRANSFORM> Frames; ///< コマごとの全部品の姿勢（コマ × 部品の順）
};

/// @brief 1ファイル分の部品・形・クリップ
struct RIG_DATA
{
	std::vector<RIG_NODE> Nodes; ///< 部品
	std::vector<RIG_VERTEX> Vertices; ///< 頂点
	std::vector<unsigned> Indices; ///< 三角形の頂点の番号
	std::vector<RIG_CLIP> Clips; ///< クリップ
};

/// @brief .rig.bin の中身を読み取る
/// @param bytes ファイルの中身
/// @param rig 読み取った結果を入れる先（失敗したら空にする）
/// @return 最後まで正しく読めたら true
bool RigCalcRead(const std::vector<unsigned char>& bytes, RIG_DATA& rig);

/// @brief クリップの番号を名前で探す
/// @return クリップの番号（なければ -1）
int RigCalcFindClip(const RIG_DATA& rig, const char* name);

/// @brief 部品の番号を名前で探す
/// @return 部品の番号（なければ -1）
int RigCalcFindNode(const RIG_DATA& rig, const char* name);

/// @brief クリップの姿勢を、コマの間を補って求める
/// @param rig 部品とクリップ
/// @param clip クリップの番号（範囲外なら BindPose）
/// @param seconds 再生位置の秒（クリップの長さの中に収める）
/// @return 全部品の、親に対する姿勢
std::vector<ANIM_TRANSFORM> RigCalcSample(const RIG_DATA& rig, int clip, float seconds);

/// @brief 2つの姿勢を混ぜる
/// @param from 重み 0 の姿勢（結果を書きこむ）
/// @param to 重み 1 の姿勢
/// @param weight 重み（0〜1）
void RigCalcBlend(std::vector<ANIM_TRANSFORM>& from, const std::vector<ANIM_TRANSFORM>& to, float weight);

/// @brief 親に対する姿勢から、モデル空間の行列を求める
std::vector<ANIM_MATRIX> RigCalcGlobals(const RIG_DATA& rig, const std::vector<ANIM_TRANSFORM>& locals);

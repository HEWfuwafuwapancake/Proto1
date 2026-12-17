#pragma once
#include "physics/versuscalc.h"

/// @brief 表彰台の一人分の位置と順位
struct PODIUM_PLACE
{
	int Slot; ///< 試合の参加枠
	int Rank; ///< 同点を含む順位
	float X; ///< カメラが正面に来たときの左右の位置
	float Height; ///< 台の高さ
};

/// @brief 結果の先頭で表示する表彰台とカメラの計算
struct PodiumCalc
{
	static constexpr int FRAMES = 150; ///< 表彰の長さ（60fps）
	PODIUM_PLACE Places[FIGHTER_COUNT]{}; ///< 画面の左から並べた台
	int Count = 0; ///< 表彰する人数
	float Angle = 0; ///< カメラの正面からの角度
	float Distance = 0; ///< カメラから台までの距離
	static constexpr int SLIDE_FRAMES = 15; ///< リザルトのせり上がり時間
	float Overlay = 0; ///< 結果パネルの表示率
	float Impact = 0; ///< 決めポーズでの光とカメラの寄り
	float Progress = 0; ///< ポーズの進み具合（0～1）

	/// @brief 確定した得点と表彰開始からのフレーム数から配置を求める
	PodiumCalc(const VersusCalc& versus, int frame);
};

#pragma once
#include "physics/versuscalc.h"

/// @brief 勝者の登場を映すカットの種類
enum PODIUM_CUT
{
	PODIUM_CUT_LAND, ///< 上から落ちて着地する全身
	PODIUM_CUT_ARM, ///< 装備した腕への寄り（勝者が1人のときだけ）
	PODIUM_CUT_FACE, ///< 顔への寄り（勝者が1人のときだけ）
	PODIUM_CUT_POSE, ///< 下から見上げる決めポーズ（結果の一覧でも続ける）
};

/// @brief 結果に出す一人分の枠と順位
struct PODIUM_PLACE
{
	int Slot; ///< 試合の参加枠
	int Rank; ///< 同点を含む順位
	float Screen; ///< 画面での左右の位置（-1：左端、0：真ん中、1：右端）
};

/// @brief 結果の画面の時間割（勝者の着地・寄り・決めポーズ・文字・順位の一覧）を、フレーム数から求める計算
/// @details 1フレームは 1/60 秒。勝利の曲（約6.3秒）に合わせてある
struct PodiumCalc
{
	static constexpr int FALL_FRAME = 12; ///< 勝者が落ち始めるフレーム
	static constexpr int LAND_FRAME = 24; ///< 着地するフレーム
	static constexpr int ARM_FRAME = 54; ///< 腕への寄りに替わるフレーム
	static constexpr int FACE_FRAME = 84; ///< 顔への寄りに替わるフレーム
	static constexpr int POSE_FRAME = 114; ///< 決めポーズに替わるフレーム
	static constexpr int TEXT_FRAME = 132; ///< 「WINNER!」の文字が叩きつけられるフレーム
	static constexpr int LIST_FRAME = 240; ///< 勝者が右へ寄り、順位の1行目が入り始めるフレーム
	static constexpr int ROW_GAP = 12; ///< 順位の行を出す間隔（フレーム）
	static constexpr int FRAMES = 378; ///< 登場の長さ。ここからメニューを選べる
	static constexpr int SLIDE_FRAMES = 15; ///< メニューがせり上がる時間（フレーム）

	PODIUM_PLACE Winners[FIGHTER_COUNT]{}; ///< 1位の人（同点なら全員。参加枠の順）
	int WinnerCount = 0; ///< 1位の人数
	PODIUM_PLACE Losers[FIGHTER_COUNT]{}; ///< 2位から下の人（順位の順）
	int LoserCount = 0; ///< 2位から下の人数
	PODIUM_CUT Cut = PODIUM_CUT_LAND; ///< 今のカット
	float CutTime = 0; ///< 今のカットの進み具合（0〜1）
	float Fall = 0; ///< 勝者の、床からの高さ（0：着地した、1：落ち始め）
	float SinceLand = 0; ///< 着地してからの秒数（着地の前は負）
	float Shake = 0; ///< 画面の揺れの強さ（0〜1）
	float Flash = 0; ///< 画面の光の強さ（0〜1）
	float Pose = 0; ///< 決めポーズの進み具合（0〜1）
	float Text = 0; ///< 「WINNER!」の文字の進み具合（0：まだ、1：叩きつけ終わった）
	float List = 0; ///< 勝者が右へ寄って一覧の並びになった割合（0〜1）
	float Overlay = 0; ///< メニューの表示の割合（0〜1）

	/// @brief 確定した得点と、結果の画面に入ってからのフレーム数から求める
	/// @param versus 試合の順位
	/// @param frame 結果の画面に入ってからのフレーム数
	PodiumCalc(const VersusCalc& versus, int frame);

	/// @brief 順位の行が横から入り終わった割合を求める
	/// @param frame 結果の画面に入ってからのフレーム数
	/// @param order 上から何行目か（0 から）
	/// @return 0（まだ画面の外）〜1（入り終わった）
	static float CalcRow(int frame, int order);
};

#pragma once

/// @file letterboxcalc.h
/// @brief ゲームの画面（1280×720）を、比率を保ってウィンドウの真ん中に置く計算（黒い帯。DirectX と Windows は使わない）

/// @brief ゲームの画面をウィンドウのどこに何倍で描くか（位置と大きさは整数のピクセル）
struct LETTERBOX
{
	float OffsetX; ///< ゲームの画面の左端のウィンドウ上の位置（左右の黒い帯の幅。整数のピクセル）
	float OffsetY; ///< ゲームの画面の上端のウィンドウ上の位置（上下の黒い帯の高さ。整数のピクセル）
	float Width; ///< ゲームの画面のウィンドウ上の幅（整数のピクセル）
	float Height; ///< ゲームの画面のウィンドウ上の高さ（整数のピクセル）
	float GameWidth; ///< ゲームの画面の幅（ゲームの座標。Width に当たる）
	float GameHeight; ///< ゲームの画面の高さ（ゲームの座標。Height に当たる）
};

/// @brief ウィンドウ上の四角（整数のピクセル。右・下は含まない端）
struct LETTERBOX_RECT
{
	float Left; ///< 左端の x
	float Top; ///< 上端の y
	float Right; ///< 右端の x（この列は含まない）
	float Bottom; ///< 下端の y（この行は含まない）
};

/// @brief ゲームの画面が収まる最大の倍率を求め、余りを左右か上下に半分ずつ分ける（位置と大きさは整数のピクセルに丸める）
/// @param windowWidth ウィンドウ（描く先）の幅
/// @param windowHeight ウィンドウ（描く先）の高さ
/// @param gameWidth ゲームの画面の幅
/// @param gameHeight ゲームの画面の高さ
/// @return 置き方（どれかが 0 以下なら、ずらしなし・ウィンドウの大きさのまま）
LETTERBOX LetterboxCalc(float windowWidth, float windowHeight, float gameWidth, float gameHeight);

/// @brief ゲームの座標の四角を、ウィンドウ上の整数のピクセルの四角に直す（端は丸めるので、となり合う四角はすき間なくつながり、画面全体は黒い帯の内側にぴったり重なる）
/// @param letterbox LetterboxCalc の結果
/// @param x ゲームの座標の左端
/// @param y ゲームの座標の上端
/// @param width ゲームの座標の幅
/// @param height ゲームの座標の高さ
/// @return ウィンドウ上の四角
LETTERBOX_RECT LetterboxCalcRect(const LETTERBOX& letterbox, float x, float y, float width, float height);

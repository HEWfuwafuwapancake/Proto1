#include "core/letterboxcalc.h"
#include <cmath>

LETTERBOX LetterboxCalc(float windowWidth, float windowHeight, float gameWidth, float gameHeight)
{
	if (windowWidth <= 0.0f || windowHeight <= 0.0f || gameWidth <= 0.0f || gameHeight <= 0.0f) {
		return { 0.0f, 0.0f, windowWidth, windowHeight, gameWidth, gameHeight };
	}
	const float scaleX = windowWidth / gameWidth;
	const float scaleY = windowHeight / gameHeight;
	const float scale = scaleX < scaleY ? scaleX : scaleY;
	// 描く範囲とクリアする範囲が1ピクセルもずれないよう、大きさと位置を整数のピクセルにする。
	float width = std::floor(gameWidth * scale + 0.5f);
	float height = std::floor(gameHeight * scale + 0.5f);
	if (width > windowWidth) width = windowWidth;
	if (height > windowHeight) height = windowHeight;
	return { std::floor((windowWidth - width) * 0.5f), std::floor((windowHeight - height) * 0.5f), width, height, gameWidth, gameHeight };
}

LETTERBOX_RECT LetterboxCalcRect(const LETTERBOX& letterbox, float x, float y, float width, float height)
{
	const float scaleX = letterbox.GameWidth > 0.0f ? letterbox.Width / letterbox.GameWidth : 1.0f;
	const float scaleY = letterbox.GameHeight > 0.0f ? letterbox.Height / letterbox.GameHeight : 1.0f;
	// 左右・上下の端を別々に丸めると、となりの四角と同じ端になり、画面全体（0〜GameWidth）は Width とぴったり同じになる。
	return {
		letterbox.OffsetX + std::floor(x * scaleX + 0.5f),
		letterbox.OffsetY + std::floor(y * scaleY + 0.5f),
		letterbox.OffsetX + std::floor((x + width) * scaleX + 0.5f),
		letterbox.OffsetY + std::floor((y + height) * scaleY + 0.5f),
	};
}

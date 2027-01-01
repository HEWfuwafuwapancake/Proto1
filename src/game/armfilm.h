#pragma once

/// @file armfilm.h
/// @brief 腕のチュートリアル映像を撮るための開発者機能（Debug ビルドだけ。Release では中身が空になる）
/// @details 起動引数 --arm-film "<設定>" と --ai-test で使う。メニューを飛ばして平らな床で DEBUG の試合を始め、
///          UI を描かずに、決めた位置から見下ろす撮影用のカメラで描く。撮り方は docs/dev/04_画面確認の方法.md の
///          「腕のチュートリアル映像を撮る」、撮影のプランは tools/arm-tutorial-plan.txt。

#ifdef _DEBUG

#include "core/dx11.h"
#include "game/arm.h"
#include <string>

/// @brief 撮影の設定（--arm-film の「名前=値;名前=値」から読む）
struct ARM_FILM_SETUP
{
	ARM_TYPE Arm = ARM_TYPE_NONE;	///< 右手に付ける腕（最強アームは両手）。名前は arm=hammer など（アイコンのファイルと同じ英語）
	float TargetDistance = 3.0f;	///< ダミーを置く、1P の前への距離（target=）
	float TargetSide = 0.0f;		///< ダミーを置く、1P の右への距離（side=。マイナスで左）
	float TargetPercent = 60.0f;	///< ダミーの %（percent=）
	float Azimuth = 75.0f;			///< カメラの向き（azimuth=。見る点から見て、1P の前を 0 度、右を 90 度、後ろを 180 度）
	float Elevation = 28.0f;		///< カメラの見下ろす角度（elevation=。度）
	float Distance = 9.0f;			///< 見る点からカメラまでの距離（distance=）
	float Ahead = 1.5f;				///< 見る点の、1P から前への距離（ahead=）
	float Height = 1.0f;			///< 見る点の、床からの高さ（height=）
	int Character = 0;				///< 1P のキャラ（character=。0：ミオ、1：ガンテツ、2：ノヴァ）
};

/// @brief 腕のチュートリアル映像の撮影モード
class ArmFilm
{
public:
	/// @brief 1P を置く位置（床の上。+X を向く）
	static constexpr float START_X = -12.0f;
	/// @brief 撮影用の平らな床の大きさ（横幅・奥行きの半分）
	static constexpr float FLOOR_HALF_SIZE = 30.0f;

	/// @brief 設定の文字を読む
	/// @param text 「名前=値;名前=値」（arm は必ず書く）
	/// @param error 読めなかったときの説明
	/// @return 読めたら true
	bool Parse(const std::string& text, std::string& error);

	/// @brief 撮影モードか（Parse に成功したか）
	bool IsActive() const { return m_Active; }

	/// @brief 撮影の設定を取得する
	const ARM_FILM_SETUP& GetSetup() const { return m_Setup; }

	/// @brief 1P の足元の位置を取得する
	XMFLOAT3 GetPlayerStart() const { return { START_X, 0.0f, 0.0f }; }

	/// @brief 1P の向きを取得する（+X 向き）
	float GetPlayerYaw() const;

	/// @brief ダミーの足元の位置を取得する
	XMFLOAT3 GetTargetPosition() const;

	/// @brief 撮影用のカメラのビュー・プロジェクション行列をシェーダーへ渡す
	/// @param aspect 画面の横÷縦
	void SetCamera(float aspect) const;

	/// @brief 床に動きの目安の線（2m おきの格子）を描く
	void DrawFloorGrid() const;

private:
	bool m_Active = false;
	ARM_FILM_SETUP m_Setup;
};

#endif

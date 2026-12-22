#pragma once

#include "core/dx11.h"
#include "game/arm.h"
#include "physics/capsuleguidecalc.h"

class ArmCapsule;
class Camera;
class FighterManager;
class Stage;
class StrongestCapsule;

/// @file capsuleguide.h
/// @brief この PC の画面だけに出す、腕カプセルへの案内
/// @details 素手の手があるときは、足元の床に近くのカプセルへ向く矢印を出し、先に腕のアイコンと距離を重ねる。
///          最強カプセルは手の状態にかかわらず HUD で案内する（画面の外なら端で脈打ち、中ならカプセルの上に付く）。
///          描画だけで、試合の計算や通信には関わらない。仕様は docs/plan/14_カプセル案内.md、選ぶ計算は physics/capsuleguidecalc.h

/// @brief 映している1人の視点から、床の矢印と最強カプセルの案内を描く
class CapsuleGuide
{
public:
	/// @brief 見る相手への参照を受け取り、アイコンと描画用の資源を用意する（DX11 の初期化後）
	/// @param stage 床の高さを調べるステージ
	/// @param fighters 全員の体
	/// @param arms スロットごとの腕（FIGHTER_COUNT 個の配列）
	/// @param cameras スロットごとのカメラ（FIGHTER_COUNT 個の配列）
	/// @param capsules 通常の腕カプセル
	/// @param strongest 最強カプセル
	void Initialize(const Stage& stage, const FighterManager& fighters, const ArmManager* arms, const Camera* cameras,
		const ArmCapsule& capsules, const StrongestCapsule& strongest);
	/// @brief 案内を消し、次の Update まで何も描かない（試合の始め・やり直し）
	void Reset();
	/// @brief 描画用の資源を解放する（アイコンは Text2DFinalize が解放する）
	void Finalize();
	/// @brief 矢印を選び直して動きを進める（試合中だけ、体・腕・カメラを動かしたあとに呼ぶ）
	/// @param slot 画面に映しているスロット番号
	/// @param showFloor 床の矢印を出すかを設定する（true：素手の手があれば出す、false：出さない（展示デモ））
	void Update(int slot, bool showFloor);
	/// @brief 床の矢印を描く（映しているカメラを設定したあと、腕カプセルの後・体の前に呼ぶ）
	void DrawFloor() const;
	/// @brief 矢印のアイコンと距離、最強カプセルの案内を描く（深度テストを切りライトを消してから、Hud::Draw の前に呼ぶ）
	/// @param centerBusy 画面の真ん中に「たおした！+1」が出ているか（true：案内を薄くする、false：ふつうに出す）
	void DrawHud(bool centerBusy) const;
	/// @brief 「光と揺れをおさえる」を設定する（true：区画の点滅と脈打ちを止める、false：ふつうに動かす）
	void SetCalm(bool calm) { m_Calm = calm; }

private:
	float FloorHeight(float x, float z) const; // その場所の床の高さ（足元と段差が大きい・床がないときは足元の床の高さ）
	void DrawArrowLabels(float dim) const; // 矢印の先に、腕のアイコンと距離を出す
	void DrawStrongest(float dim) const; // 最強カプセルのアイコンと距離（画面の外なら端に向きの矢印も）

	const Stage* m_Stage = nullptr;
	const FighterManager* m_Fighters = nullptr;
	const ArmManager* m_Arms = nullptr;
	const Camera* m_Cameras = nullptr;
	const ArmCapsule* m_Capsules = nullptr;
	const StrongestCapsule* m_Strongest = nullptr;
	CapsuleGuideCalc m_Calc;
	VEC3 m_Feet = {}; // 案内している人の足元
	float m_FloorY = 0.0f; // 足元の真下の床の高さ
	int m_Slot = -1; // 映しているスロット（-1 なら何も描かない）
	float m_Seconds = 0.0f; // 点滅・脈打ちの経過秒数
	bool m_Calm = false; // 「光と揺れをおさえる」（オプション）
	int m_Icons[ARM_TYPE_COUNT] = {}; // 腕のアイコンの画像（素手は -1）
	ID3D11Buffer* m_Vertices = nullptr;
	ID3D11DepthStencilState* m_ReadDepth = nullptr; // 奥行きは比べるが書き込まない
};

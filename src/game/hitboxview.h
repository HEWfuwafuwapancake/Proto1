#pragma once

#include "physics/collision.h"

class FighterManager;

/// @brief 攻撃の当たり判定を描く色の種類（ふつうは赤。最強アームの技は見分けられるように色を変える）
enum HITBOX_COLOR
{
	HITBOX_COLOR_ATTACK, ///< ふつうの攻撃（赤）
	HITBOX_COLOR_RUSH, ///< 最強アームの地砕き突進の範囲（オレンジ）
	HITBOX_COLOR_FIST, ///< 最強アームの巨大拳の通り道（紫）
	HITBOX_COLOR_RING, ///< 最強アームの異空間の輪（水色）
	HITBOX_COLOR_COUNT ///< 色の種類の数（色ではない）
};

/// @brief 武器のお試し用に、攻撃の当たり判定（赤）と体の当たり判定（白）を半透明で見せる（見た目だけ）
/// @details 腕が当たりを調べた形を FighterManager 経由で受け取り、少しの間だけ残して描く（速い攻撃の通り道も見える）。
///          F8 で表示を切り替える（オフラインだけ）。表示していない間は記録もしない
class HitboxView
{
public:
	/// @brief 記録を消し、表示を消す（起動時）
	void Initialize();
	/// @brief 記録を消す（試合の始めとやり直し。表示の切り替えはそのまま）
	void Reset();
	/// @brief 記録した形の残り時間を進め、時間が切れた形を消す
	void Update();
	/// @brief 体（白）と記録した攻撃の形（赤）を、奥行きを比べずに重ねて描く（3D の最後に呼ぶ）
	/// @param fighters 体の当たり判定を読む体の管理
	void Draw(const FighterManager& fighters) const;
	/// @brief 表示を設定する（true：見せる、false：見せない）
	void SetVisible(bool visible);
	/// @brief 表示しているなら true を返す
	bool IsVisible() const { return m_Visible; }
	/// @brief 攻撃の当たりを調べた球を記録する
	/// @param sphere 球
	/// @param color 描く色の種類
	void AddSphere(const SPHERE& sphere, HITBOX_COLOR color = HITBOX_COLOR_ATTACK);
	/// @brief 攻撃の当たりを調べたカプセル（太さのある線・振りの通り道）を記録する
	/// @param capsule カプセル
	/// @param color 描く色の種類
	void AddCapsule(const CAPSULE& capsule, HITBOX_COLOR color = HITBOX_COLOR_ATTACK);
	/// @brief 攻撃の当たりを調べた、線に沿って伸ばした箱（巨大拳の通り道）を記録する
	/// @param start 箱の一方の端の面の中心
	/// @param end 箱のもう一方の端の面の中心
	/// @param width 箱の幅（伸ばす向きに直角で、水平に近い向き）
	/// @param height 箱の厚さ（伸ばす向きと幅の両方に直角な向き）
	/// @param color 描く色の種類
	void AddBox(const VEC3& start, const VEC3& end, float width, float height, HITBOX_COLOR color = HITBOX_COLOR_ATTACK);
	/// @brief 攻撃の当たりを調べた扇（上下に幅がある）を記録する
	/// @param origin 扇の中心
	/// @param forward 扇の正面（上下に傾いていれば、扇も傾けて描く）
	/// @param minRadius 内側の半径
	/// @param radius 外側の半径
	/// @param halfAngle 左右それぞれの開き（ラジアン）
	/// @param halfHeight 扇の面から上下それぞれの幅
	void AddSector(const VEC3& origin, const VEC3& forward, float minRadius, float radius, float halfAngle, float halfHeight);

private:
	enum HITBOX_KIND { HITBOX_SPHERE, HITBOX_CAPSULE, HITBOX_SECTOR, HITBOX_BOX };
	struct HITBOX
	{
		HITBOX_KIND Kind; // 形の種類
		VEC3 Start; // 球・扇の中心、カプセルの片方の端
		VEC3 End; // カプセルのもう片方の端、扇の正面の向き
		float Radius; // 半径（扇は外側）
		float MinRadius; // 扇の内側の半径
		float HalfAngle; // 扇の左右の開き（箱は幅）
		float HalfHeight; // 扇の上下の幅（箱は厚さ）
		float Seconds; // 残り秒数
		HITBOX_COLOR Color = HITBOX_COLOR_ATTACK; // 描く色の種類
	};
	static constexpr int MAX_HITBOXES = 256;
	void Add(const HITBOX& hitbox);
	void DrawSector(const HITBOX& hitbox, float alpha) const;
	HITBOX m_Hitboxes[MAX_HITBOXES] = {};
	int m_Count = 0;
	bool m_Visible = false;
};

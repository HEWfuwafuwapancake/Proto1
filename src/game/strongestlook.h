#pragma once
#include "core/dx11.h"
#include "game/character.h"
#include "physics/vec3.h"
#include "render/rigmodel.h"
#include <memory>

/// @file strongestlook.h
/// @brief 最強アームの手元の腕（3体それぞれの形）・異空間の輪・巨大拳の描画（当たりは arm_strongest）

/// @brief 手元の腕のクリップ
enum class STRONGEST_ARM_CLIP
{
	Tap, ///< 単押し
	Charge, ///< 長押しの構え
	Slam, ///< 跳躍と叩きつけ
	Idle, ///< 待機（くり返す）
	Equip, ///< 装着
	Count ///< クリップの数
};

/// @brief 輪の置き方と見え方
struct STRONGEST_PORTAL
{
	VEC3 Center{}; ///< 中心
	VEC3 Facing{ 0.0f, 0.0f, 1.0f }; ///< 拳が出る向き（長さ1）
	VEC3 Up{ 0.0f, 1.0f, 0.0f }; ///< 輪の 12 時の向き（長さ1。Facing に垂直）
	float Frame = 0.0f; ///< 開閉のコマ（strongestlookcalc.h）
	float Seconds = 0.0f; ///< 内側の輪と渦を回す秒
	float SpinRate = 1.0f; ///< 回る速さの倍率
	float Glow = 1.0f; ///< 飾りの光の明るさ
	float Extend = -10.0f; ///< 輪の面から拳の中心までの長さ（m。膜の穴に使う）
	float Omen = 0.0f; ///< 膜に浮かぶ拳の模様の濃さ
};

/// @brief 巨大拳の置き方と見え方
struct STRONGEST_FIST
{
	VEC3 Direction{ 0.0f, 0.0f, 1.0f }; ///< 輪の中心から拳へ向かう向き（長さ1）
	VEC3 Back{ 0.0f, 1.0f, 0.0f }; ///< 手の甲を向けたい側（Direction と平行でなければよい）
	float Extend = 0.0f; ///< 輪の中心から拳の中心までの長さ（m）
	float Frame = 0.0f; ///< 装甲とひねりのコマ
	float Recoil = 0.0f; ///< 装甲が沈んだ割合（0〜1）
	float Dissolve = 0.0f; ///< 指先からほどけた割合（0〜1）
	float Glow = 1.0f; ///< 合図の光の明るさ
};

/// @brief 片手ぶんの最強アームの見た目
class StrongestLook
{
public:
	/// @brief モデルを読む（同じモデルは全員で共有する）
	/// @param hand 左 0・右 1（左は右を左右に反転する）
	explicit StrongestLook(int hand);
	/// @brief 手元の腕の姿勢を進める
	/// @param character 着けているキャラ
	/// @param clip 見せるクリップ
	/// @param seconds クリップの再生位置の秒
	/// @param dt 前に描いてからの秒（クリップを替えたときのつなぎに使う）
	void StepArm(CHARACTER_TYPE character, STRONGEST_ARM_CLIP clip, float seconds, float dt);
	/// @brief 手元の腕の、肩から手首への向きを取得する
	/// @param yaw 体の向き（ラジアン）
	VEC3 GetArmDirection(float yaw) const;
	/// @brief 手元の腕を描く
	/// @param shoulder 肩の位置
	/// @param yaw 体の向き（ラジアン）
	/// @param direction 肩から手首への向き（GetArmDirection と違えば、最短の向きに回す）
	/// @param scale 大きさの倍率
	/// @param glow 手の甲の光の明るさ
	void DrawArm(const VEC3& shoulder, float yaw, const VEC3& direction, float scale, float glow) const;
	/// @brief 表彰台などで、待機の姿勢の腕を決めた向きに描く
	/// @param character 着けているキャラ
	/// @param shoulder 肩の位置
	/// @param direction 肩から手首への向き
	/// @param scale 大きさの倍率
	void DrawResting(CHARACTER_TYPE character, const VEC3& shoulder, const VEC3& direction, float scale) const;
	/// @brief 輪の枠と飾りを描く
	void DrawPortal(const STRONGEST_PORTAL& portal) const;
	/// @brief 輪の膜を描く（半透明なので、不透明な物をすべて描いたあとに呼ぶ）
	void DrawFilm(const STRONGEST_PORTAL& portal) const;
	/// @brief 輪の面より奥を隠して、巨大拳を描く
	void DrawFist(const STRONGEST_PORTAL& portal, const STRONGEST_FIST& fist) const;
	/// @brief 台やカプセルに飾る、小さな巨大拳を描く
	/// @param root 腕の根元の位置
	/// @param direction 根元から拳への向き
	/// @param length 全体の長さ（m）
	void DrawTrophy(const VEC3& root, const VEC3& direction, float length) const;

private:
	XMMATRIX GetPortalWorld(const STRONGEST_PORTAL& portal) const;
	float GetSide() const { return m_Hand == 0 ? -1.0f : 1.0f; }
	int m_Hand;
	std::shared_ptr<RigModel> m_Arms[CHARACTER_COUNT];
	std::shared_ptr<RigModel> m_Fist;
	std::shared_ptr<RigModel> m_Portal;
	std::shared_ptr<PortalFilm> m_Film;
	CHARACTER_TYPE m_Character{};
	STRONGEST_ARM_CLIP m_Clip = STRONGEST_ARM_CLIP::Count;
	float m_BlendSeconds = 0.0f; // クリップを替えてからの秒
	std::vector<ANIM_TRANSFORM> m_Pose; // 今見せている姿勢
	std::vector<ANIM_TRANSFORM> m_From; // クリップを替える直前の姿勢
};

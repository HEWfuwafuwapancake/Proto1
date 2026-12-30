#pragma once

#include "render/toyrender.h"

class FighterManager;

/// @brief 被弾・場外・腕破壊・撃墜の図形演出を管理する
class ToyEffectManager
{
public:
	/// @brief 描画の準備をする
	void Initialize();
	/// @brief 試合の切り替えで図形を消す
	void Reset();
	/// @brief 描画用の資源を解放する
	void Finalize();
	/// @brief 図形を1組出す。follow は得点・取得した人の番号、固定位置なら -1
	void Spawn(TOY_KIND kind, const VEC3& position, const PARTICLE_COLOR& color, int follow = -1);
	/// @brief 寿命と星の追従位置を進める
	void Update(const FighterManager& fighters);
	/// @brief 各ビューの3D描画の最後に図形を描く
	void Draw(const ParticleCalc& particles) const;

private:
	ToyBursts m_Bursts{};
	ToyRenderer m_Renderer;
};

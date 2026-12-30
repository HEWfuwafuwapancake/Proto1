#pragma once

#include "core/dx11.h"
#include "physics/toycalc.h"
#include "physics/particlecalc.h"
#include <array>

/// @brief 同時に出た図形を1組として管理する
struct TOY_BURST
{
	TOY_KIND Kind = TOY_COUNT; ///< 空きは TOY_COUNT
	VEC3 Position{}; ///< 発生位置または追従先
	PARTICLE_COLOR Color{}; ///< 発生時に決めた色
	int Follow = -1; ///< 星・取得演出が追従する人
	float Age = 0.0f; ///< 経過秒数
	VEC3 Origin{}; ///< 取得時のカプセルの位置
};

/// @brief 同時に表示できる演出の組数
constexpr int TOY_MAX_BURSTS = 48;
using ToyBursts = std::array<TOY_BURST, TOY_MAX_BURSTS>;

/// @brief 図形を各画面のカメラに正対させ、画像ごとにまとめて描く
class ToyRenderer
{
public:
	/// @brief 図形の画像と描画用の資源を用意する
	void Initialize();
	/// @brief 描画用の資源を解放する
	void Finalize();
	/// @brief 現在のビューで有効な図形を描く
	void Draw(const ToyBursts& bursts, const ParticleCalc& particles) const;

private:
	ID3D11ShaderResourceView* m_ToyTextures[TOY_COUNT]{};
	ID3D11Buffer* m_ToyVertices = nullptr;
	ID3D11DepthStencilState* m_ReadDepth = nullptr;
};

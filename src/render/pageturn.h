#pragma once

#include "core/dx11.h"
#include <wrl/client.h>

/// @brief 前の画面を紙の表に貼り、右下を持ち上げて左へめくる演出
class PageTurn
{
public:
	/// @brief 全画面の描画後、黒い帯を除いたビューポートを GPU 上に保存する
	void Capture();
	/// @brief 次の画面の上にめくりかけの紙を描く（深度テストとライトは無効にして呼ぶ）
	/// @param progress めくる進み具合（0 は保存した画面、1 で紙が画面外へ抜ける）
	void Draw(float progress) const;
	/// @brief 保存した画面と描画用のリソースを解放する
	void Finalize();

private:
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_Paper;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_View;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_Clamp;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_Vertices;
};

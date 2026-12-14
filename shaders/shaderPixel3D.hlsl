#include "shaderCommon.hlsli"
#include "toyRoom.hlsli"


Texture2D tex : register(t0);
SamplerState samplerState : register(s0);

//ピクセルシェーダ
float4 main(PS_IN input) : SV_TARGET
{
	float4 color = input.Diffuse;

	// テクスチャを使うときだけ、テクスチャの色を掛ける
	if (Material.TextureEnable)
	{
		color *= tex.Sample(samplerState, input.TexCoord);
	}

	// 郵便局（子供部屋）を描くときだけ、部屋の光・影・模様を足す
	if (FogTone.w > 0.0)
	{
		color.rgb = ToyLighting(input, color.rgb);
	}

	// マップの景観を描くときだけ霧を掛ける（霧がなければそのまま）
	color.rgb = ApplyFog(color.rgb, input.WorldPosition);

	return color;
}

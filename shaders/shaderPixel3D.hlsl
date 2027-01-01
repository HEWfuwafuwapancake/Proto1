#include "shaderCommon.hlsli"
#include "toyRoom.hlsli"
#include "portalFilm.hlsli"


Texture2D tex : register(t0);
SamplerState samplerState : register(s0);

// 明るい空と暗い床、上方の照明を簡略化して映し込む。背景の派手な模様は反射させない。
float3 FighterPaint(PS_IN input)
{
	float3 n = normalize(mul(input.WorldNormal, (float3x3)View));
	float3 eye = normalize(-mul(float4(input.WorldPosition, 1.0), View).xyz);
	float3 key = normalize(float3(-0.5, 0.85, -0.65));
	float3 reflected = reflect(-eye, n);
	float3 base = input.Diffuse.rgb;
	float metal = input.Surface.x;
	float badge = input.Surface.y;
	float light = saturate(dot(n, key));
	float edge = 1.0 - saturate(dot(n, eye));
	float gloss = pow(saturate(dot(reflected, key)), 32.0);
	float sky = smoothstep(-0.18, 0.24, reflected.y);
	float strip = 1.0 - smoothstep(0.03, 0.18, abs(reflected.y - 0.55));
	float3 enamel = base * (0.53 + 0.56 * light) + 0.12 * gloss;
	float3 steel = base * (0.42 + 0.38 * light + 0.47 * sky)
		+ lerp(base, 1.0, 0.48) * (0.52 * strip + 0.8 * gloss);
	float3 color = lerp(enamel, steel, metal);
	// 逆光でも胸・背中と脚の識別色を保つ。輪郭は暗くして白い背景からも分離する。
	// 識別パネルは落ち着いた半光沢塗装。HUD の原色はそのまま残す。
	float3 panel = lerp(base, float3(0.41, 0.45, 0.51), 0.27);
	color = lerp(color, panel * (0.64 + 0.35 * light) + 0.10 * gloss + 0.04 * strip, badge);
	if (RigMode.z > 0.5 && input.Surface.z > 0.5)
	{
		// 部品のモデルの光る所。0.8 は、明るさを合図に合わせて変える部品。
		float power = input.Surface.z < 0.9 ? RigMode.x : 1.0;
		color = base * (0.55 + 0.6 * power) + max(power - 0.9, 0.0) * 0.45;
	}
	else
	{
		color = lerp(color, base * 1.08, input.Surface.z);
	}
	color += Material.Diffuse.rgb * 0.12 * smoothstep(0.4, 0.78, edge);
	color *= 1.0 - 0.75 * smoothstep(0.71, 0.97, edge);
	// Surface.b が 0.25 の肌には暖色の回り込みを使い、識別色の反射を避ける。
	if (input.Surface.z > 0.1 && input.Surface.z < 0.5)
	{
		float wrap = saturate(0.5 + 0.5 * dot(n, key));
		color = base * lerp(float3(0.79, 0.62, 0.60), float3(1.04, 1.02, 1.00), wrap);
	}
	if (RigMode.y > 0.0)
	{
		// 切り取った面のきわに紫の光を付ける。
		float a = dot(RigClipA.xyz, RigClipA.xyz) > 0.0 ? dot(RigClipA.xyz, input.WorldPosition) + RigClipA.w : 1.0;
		float b = dot(RigClipB.xyz, RigClipB.xyz) > 0.0 ? dot(RigClipB.xyz, input.WorldPosition) + RigClipB.w : 1.0;
		float rim = 1.0 - saturate(min(a, b) / RigMode.y);
		color = lerp(color, float3(0.80, 0.62, 1.0), rim * rim);
	}
	return lerp(saturate(color), float3(0.12, 0.10, 0.10), Material.Ambient.a);
}

//ピクセルシェーダ
float4 main(PS_IN input) : SV_TARGET
{
	float4 color = input.Diffuse;
	if (RigMode.w > 0.5)
	{
		return PortalFilm(input.TexCoord);
	}
	if (input.Surface.w > 0.5)
	{
		return float4(FighterPaint(input), color.a);
	}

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

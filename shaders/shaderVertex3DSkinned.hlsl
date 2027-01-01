#include "shaderCommon.hlsli"

struct SKINNED_IN
{
	float3 Position : POSITION0;
	float3 Normal : NORMAL0;
	uint4 BoneIndices : BLENDINDICES0;
	float4 Weights : BLENDWEIGHT0;
	float3 Paint : COLOR0;
	float3 Surface : COLOR1;
};

struct SKINNED_OUT
{
	PS_IN Pixel;
	float2 Clip : SV_ClipDistance0; // 負の側は描かない（部品のモデルだけが使う）
};

// 切り取る面からの距離。法線がない面は切らない。
float ClipSide(float4 plane, float3 world)
{
	return dot(plane.xyz, plane.xyz) > 0.0f ? dot(plane.xyz, world) + plane.w : 1.0f;
}

SKINNED_OUT main(SKINNED_IN input)
{
	VS_IN vertex;
	vertex.Position = 0.0f;
	vertex.Normal = 0.0f;
	vertex.Diffuse = 1.0f;
	vertex.TexCoord = 0.0f;

	// 4本の骨で位置と法線を変形し、重みで足し合わせる。
	[unroll]
	for (int i = 0; i < 4; ++i)
	{
		matrix bone = Bones[input.BoneIndices[i]];
		vertex.Position += mul(float4(input.Position, 1.0f), bone) * input.Weights[i];
		vertex.Normal += mul(input.Normal, (float3x3)bone) * input.Weights[i];
	}
	SKINNED_OUT result;
	PS_IN output = TransformAndLight(vertex);
	// 残像と軌道案内は従来どおり全体を指定色で描く。
	if (Material.Diffuse.a >= 1.0f)
	{
		output.Diffuse.rgb = lerp(input.Paint, Material.Diffuse.rgb, input.Surface.y);
		output.Surface = float4(input.Surface, 1.0f);
	}
	result.Pixel = output;
	result.Clip = float2(ClipSide(RigClipA, output.WorldPosition), ClipSide(RigClipB, output.WorldPosition));
	return result;
}

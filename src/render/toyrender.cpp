#include "render/toyrender.h"
#include "core/shader.h"
#include "render/texture.h"
#include <math.h>

// 調整用の値
static constexpr float DUST_PULL = 1.1f; // 土ぼこりをカメラの側へ寄せる距離（同じ所にある巨大な拳に隠れないようにする。画面での位置と大きさは変わらない）

void ToyRenderer::Initialize()
{
	static constexpr const char* files[TOY_COUNT] = {
		"assets/textures/effects/damage-triangle-matte.png",
		"assets/textures/effects/ringout-side.png",
		"assets/textures/effects/arm-break.png",
		"assets/textures/effects/winner-stars.png",
		"assets/textures/effects/smoke-circle.png",
		"assets/textures/effects/smoke-circle.png",
		"assets/textures/effects/gimmick-equal.png",
		"assets/textures/effects/capsule-hex.png",
		"assets/textures/effects/capsule-hex.png"
	};
	for (int i = 0; i < TOY_COUNT; ++i) m_ToyTextures[i] = TextureLoadFromFile(files[i], true);
	D3D11_BUFFER_DESC buffer{};
	buffer.Usage = D3D11_USAGE_DYNAMIC;
	buffer.ByteWidth = sizeof(VERTEX_3D) * (TOY_MAX_BURSTS * TOY_MAX_PIECES + ParticleCalc::MAX_PARTICLES) * 6;
	buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	DirectXGetDevice()->CreateBuffer(&buffer, nullptr, &m_ToyVertices);
	D3D11_DEPTH_STENCIL_DESC depth{};
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	DirectXGetDevice()->CreateDepthStencilState(&depth, &m_ReadDepth);
}

void ToyRenderer::Finalize()
{
	SAFE_RELEASE(m_ToyVertices);
	SAFE_RELEASE(m_ReadDepth);
	for (auto& texture : m_ToyTextures) SAFE_RELEASE(texture);
}

// 各ビューのカメラに正対するよう、ビュー座標で板を作り、逆ビュー行列でワールドへ戻す。
void ToyRenderer::Draw(const ToyBursts& bursts, const ParticleCalc& particles) const
{
	if (!m_ToyVertices || !m_ReadDepth) return;
	bool active = false;
	for (const auto& burst : bursts) if (burst.Kind != TOY_COUNT) active = true;
	if (!active) {
		for (int i = 0; i < particles.GetCapacity(); ++i) {
			if (particles.IsAlive(i) && particles.Get(i).Shape == PARTICLE_SHAPE_CIRCLE) {
				active = true;
				break;
			}
		}
		if (!active) return;
	}

	XMMATRIX view, inverse;
	XMFLOAT2 projection;
	Shader_GetBillboardCamera(view, inverse, projection);
	ID3D11DeviceContext* context = DirectXGetDeviceContext();
	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(context->Map(m_ToyVertices, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	VERTEX_3D* vertices = static_cast<VERTEX_3D*>(mapped.pData);
	int counts[TOY_COUNT]{};
	int n = 0;
	const auto appendQuad = [&](float x, float y, float z, float c, float s, const XMFLOAT4& color) {
		const XMFLOAT3 normal{ 0, 0, -1 };
		const VERTEX_3D a{ { x-c-s, y-s+c, z }, normal, color, { 0, 0 } };
		const VERTEX_3D b{ { x+c-s, y+s+c, z }, normal, color, { 1, 0 } };
		const VERTEX_3D d{ { x+c+s, y+s-c, z }, normal, color, { 1, 1 } };
		const VERTEX_3D e{ { x-c+s, y-s-c, z }, normal, color, { 0, 1 } };
		vertices[n++] = a; vertices[n++] = b; vertices[n++] = e;
		vertices[n++] = b; vertices[n++] = d; vertices[n++] = e;
	};
	for (int kind = 0; kind < TOY_COUNT; ++kind) {
		const int first = n;
		for (const auto& burst : bursts) {
			if (burst.Kind != kind || !m_ToyTextures[kind]) continue;
			const VEC3& p = burst.Position;
			XMFLOAT3 center;
			XMStoreFloat3(&center, XMVector3TransformCoord(XMVectorSet(p.X, p.Y, p.Z, 1.0f), view));
			if (center.z <= 0.0f) continue;
			float scale = 1.0f;
			if (kind == TOY_OUT) {
				// 場外位置を動かさず、距離に応じて大きさだけを調整する。
				const float halfW = center.z / projection.x, halfH = center.z / projection.y;
				const float span = fminf(halfW, halfH);
				scale = fminf(span * 0.17f, fmaxf(1.0f, span * 0.095f));
			}
			if (kind == TOY_DUST && center.z > DUST_PULL * 2.0f) {
				scale = (center.z - DUST_PULL) / center.z;
				center = { center.x * scale, center.y * scale, center.z * scale };
			}
			for (int i = 0; i < ToyCalcCount(burst.Kind); ++i) {
				const TOY_POSE pose = ToyCalcPose(burst.Kind, i, burst.Age);
				const float radius = 0.5f * scale * pose.Size;
				const float c = radius * cosf(pose.Angle), s = radius * sinf(pose.Angle);
				const VEC3 side = ToyCalcOffset(burst.Kind, i);
				XMFLOAT3 offset;
				XMStoreFloat3(&offset, XMVector3TransformNormal(XMVectorSet(side.X, side.Y, side.Z, 0.0f), view));
				const float x = center.x + offset.x + scale * pose.X, y = center.y + offset.y + scale * pose.Y, z = center.z + offset.z;
				const XMFLOAT4 color{ burst.Color.R, burst.Color.G, burst.Color.B, burst.Color.A * pose.Alpha };
				appendQuad(x, y, z, c, s, color);
			}
		}
		// 通常の煙も土ぼこりの○と同じ画像・深度設定でまとめて描く。
		if (kind == TOY_DUST && m_ToyTextures[kind]) {
			for (int i = 0; i < particles.GetCapacity(); ++i) {
				if (!particles.IsAlive(i)) continue;
				const PARTICLE& particle = particles.Get(i);
				if (particle.Shape != PARTICLE_SHAPE_CIRCLE) continue;
				const VEC3& p = particle.Position;
				XMFLOAT3 center;
				XMStoreFloat3(&center, XMVector3TransformCoord(XMVectorSet(p.X, p.Y, p.Z, 1.0f), view));
				if (center.z <= 0.0f) continue;
				const PARTICLE_COLOR tint = ParticleCalcColor(particle);
				appendQuad(center.x, center.y, center.z, ParticleCalcSize(particle) * 0.5f, 0.0f,
					{ tint.R, tint.G, tint.B, tint.A });
			}
		}
		counts[kind] = n - first;
	}
	context->Unmap(m_ToyVertices, 0);
	if (n == 0) return;

	Shader_Begin();
	Shader_SetWorldMatrix(inverse);
	MATERIAL material{};
	material.Diffuse = material.Ambient = { 1, 1, 1, 1 };
	material.TextureEnable = TRUE;
	Shader_SetMaterial(material);
	Shader_SetLightEnable(false);
	const UINT stride = sizeof(VERTEX_3D), offset = 0;
	context->IASetVertexBuffers(0, 1, &m_ToyVertices, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	// 全図形を手前の物体で隠す。半透明の図形自身は深度を書き込まない。
	context->OMSetDepthStencilState(m_ReadDepth, 0);
	int start = 0;
	for (int kind = 0; kind < TOY_COUNT; ++kind) {
		if (!counts[kind]) continue;
		context->PSSetShaderResources(0, 1, &m_ToyTextures[kind]);
		context->Draw(counts[kind], start);
		start += counts[kind];
	}
	ID3D11ShaderResourceView* empty = nullptr;
	context->PSSetShaderResources(0, 1, &empty);
	SetDepthEnable(true);
	Shader_SetLightEnable(true);
	Shader_SetWorldMatrix(XMMatrixIdentity());
}

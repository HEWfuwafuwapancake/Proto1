#include "render/pageturn.h"
#include "core/shader.h"
#include <algorithm>
#include <cmath>

using Microsoft::WRL::ComPtr;

// 調整用の値（1280×720 の画面上のピクセル）
static constexpr int CURL_STEPS = 40; // 半円の分割数。真ん中で紙の表と裏を分ける
static constexpr float CURL_RADIUS = 92.0f;
static constexpr float SHADOW_WIDTH = 86.0f;
static constexpr float WIDTH = SCREEN_WIDTH;
static constexpr float HEIGHT = SCREEN_HEIGHT;
static constexpr int ROWS = CURL_STEPS + 1 + 4; // 曲げた部分と、長方形の四隅
static constexpr int MAX_VERTICES = 6 + ROWS * 12; // 影の3列と、表・裏・両端の影と縁取り

void PageTurn::Finalize()
{
	m_View.Reset();
	m_Paper.Reset();
	m_Clamp.Reset();
	m_Vertices.Reset();
}

void PageTurn::Capture()
{
	// キャプチャに失敗したときに前回の絵が出ないようにする。
	Finalize();
	auto* context = DirectXGetDeviceContext();
	auto* device = DirectXGetDevice();
	ComPtr<ID3D11RenderTargetView> target;
	context->OMGetRenderTargets(1, target.GetAddressOf(), nullptr);
	D3D11_VIEWPORT vp{};
	UINT count = 1;
	context->RSGetViewports(&count, &vp);
	if (!target || vp.Width < 1 || vp.Height < 1) return;
	ComPtr<ID3D11Resource> source;
	target->GetResource(source.GetAddressOf());
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = static_cast<UINT>(vp.Width);
	desc.Height = static_cast<UINT>(vp.Height);
	desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // dx11.cpp のバックバッファと同じ
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	D3D11_BUFFER_DESC buffer{};
	buffer.Usage = D3D11_USAGE_DYNAMIC;
	buffer.ByteWidth = sizeof(VERTEX_3D) * MAX_VERTICES;
	buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	D3D11_SAMPLER_DESC sampler{};
	sampler.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
	sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
	if (FAILED(device->CreateTexture2D(&desc, nullptr, m_Paper.GetAddressOf()))
		|| FAILED(device->CreateShaderResourceView(m_Paper.Get(), nullptr, m_View.GetAddressOf()))
		|| FAILED(device->CreateSamplerState(&sampler, m_Clamp.GetAddressOf()))
		|| FAILED(device->CreateBuffer(&buffer, nullptr, m_Vertices.GetAddressOf()))) {
		Finalize();
		return;
	}
	const UINT x = static_cast<UINT>(vp.TopLeftX), y = static_cast<UINT>(vp.TopLeftY);
	const D3D11_BOX area{ x, y, 0, x + desc.Width, y + desc.Height, 1 };
	context->CopySubresourceRegion(m_Paper.Get(), 0, 0, 0, 0, source.Get(), 0, &area);
}

void PageTurn::Draw(float progress) const
{
	if (!m_View || progress >= 1.0f) return;
	const float p = (std::max)(0.0f, progress);
	const float ease = p * p * (3.0f - 2.0f * p);
	// 右下の角を先に持ち上げ、めくり終わるにつれて折り目を縦にする。
	// 紙の上の座標を、折り目に垂直な s と平行な t に回して扱う。
	const float angle = 0.42f - 0.34f * ease;
	const float nx = cosf(angle), ny = sinf(angle);
	const float extent = WIDTH * nx + HEIGHT * ny;
	const float radius = CURL_RADIUS * (0.35f + 0.65f * sinf(XM_PI * p));
	const float fold = extent - (extent + radius + SHADOW_WIDTH) * ease;
	const float edge = fold + radius;
	float cuts[ROWS]{ 0, WIDTH * nx, HEIGHT * ny, extent };
	for (int i = 0; i <= CURL_STEPS; ++i) cuts[4 + i] = fold + radius * (XM_PI * i / CURL_STEPS);
	const float tangent = cuts[4 + CURL_STEPS / 2];
	std::sort(cuts, cuts + ROWS);

	auto* context = DirectXGetDeviceContext();
	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(context->Map(m_Vertices.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	auto* vertices = static_cast<VERTEX_3D*>(mapped.pData);
	UINT used = 0;
	const auto vertex = [&](float s, float t, float projected, const XMFLOAT4& color) {
		const XMFLOAT3 pos{ nx * projected - ny * t, ny * projected + nx * t, 0.0f };
		const XMFLOAT2 uv{ (nx * s - ny * t) / WIDTH, (ny * s + nx * t) / HEIGHT };
		vertices[used++] = { pos, { 0, 0, -1 }, color, uv };
	};
	// 次の画面に落ちる影。曲面の端から離れるにつれて薄くする。
	for (float offset : { 0.0f, 0.26f, 1.0f }) {
		const float s = edge + offset * SHADOW_WIDTH;
		const XMFLOAT4 shadow{ 0.12f, 0.04f, 0.21f, 0.43f * (1 - offset) * (1 - offset) };
		vertex(s, -WIDTH * ny, s, shadow);
		vertex(s, HEIGHT * nx, s, shadow);
	}
	const UINT front = used;
	// 半円に沿って紙を曲げ、90度を過ぎたら裏。180度より先は裏向きのまままっすぐ伸ばす。
	// 座標 s は紙の長さで、投影後も元の s から UV を求めるので印刷面が滑らない。
	enum Strip { FACE, TOP_SHADOW, BOTTOM_SHADOW, BACK, TOP_TRIM, BOTTOM_TRIM };
	const auto strip = [&](Strip part) {
		for (float s : cuts) {
			if (s < 0 || s > extent || (part == FACE ? s > tangent : s < tangent)) continue;
			const float arc = (s - fold) / radius;
			const float bend = (std::min)(XM_PI, (std::max)(0.0f, arc));
			const float projected = arc < 0 ? s : fold + radius * sinf(bend) - radius * (arc - bend);
			// 斜めに切った線分の両端を、元のページの四辺との交点にする。
			const float top = (std::max)(-s * ny / nx, (s * nx - WIDTH) / ny);
			const float bottom = (std::min)(s * nx / ny, (HEIGHT - s * ny) / nx);
			const float shade = sinf(bend);
			if (part == TOP_SHADOW || part == BOTTOM_SHADOW) {
				const bool upper = part == TOP_SHADOW;
				const float t = upper ? top : bottom;
				const float lift = 1 - shade;
				vertex(s, t, projected, { 0.15f, 0.07f, 0.22f, 0.32f * lift });
				vertex(s, t + (upper ? -32 : 48) * lift, projected, { 0.15f, 0.07f, 0.22f, 0 });
				continue;
			}
			const float light = 1.0f - 0.48f * shade * shade;
			if (part == TOP_TRIM || part == BOTTOM_TRIM) {
				// 裏の上下に細い色紙の縁を付ける。角では紙の幅に合わせて細くする。
				const bool upper = part == TOP_TRIM;
				const float span = (std::min)(0.5f * (bottom - top), 7.0f);
				const float t = upper ? top : bottom;
				vertex(s, t, projected, { 0.54f * light, 0.23f * light, 0.45f * light, 1 });
				vertex(s, t + (upper ? span : -span), projected, { light, 0.74f * light, 0.29f * light, 1 });
				continue;
			}
			const float gloss = 0.12f * sinf(2.0f * bend);
			const XMFLOAT4 paper = part == FACE ? XMFLOAT4{ light + gloss, light + gloss, light + gloss, 1 }
				: XMFLOAT4{ light, light * 0.935f, light * 0.78f + 0.12f * shade, 1 };
			vertex(s, top, projected, paper);
			vertex(s, bottom, projected, paper);
		}
	};
	strip(FACE);
	const UINT topShadow = used;
	strip(TOP_SHADOW);
	const UINT bottomShadow = used;
	strip(BOTTOM_SHADOW);
	const UINT back = used;
	strip(BACK);
	const UINT topTrim = used;
	strip(TOP_TRIM);
	const UINT bottomTrim = used;
	strip(BOTTOM_TRIM);
	context->Unmap(m_Vertices.Get(), 0);

	ComPtr<ID3D11RasterizerState> raster;
	ComPtr<ID3D11BlendState> blend;
	ComPtr<ID3D11SamplerState> sampler;
	ComPtr<ID3D11ShaderResourceView> view;
	ComPtr<ID3D11Buffer> previousBuffer;
	UINT previousStride = 0, previousOffset = 0;
	D3D11_PRIMITIVE_TOPOLOGY topology{};
	context->IAGetVertexBuffers(0, 1, previousBuffer.GetAddressOf(), &previousStride, &previousOffset);
	context->IAGetPrimitiveTopology(&topology);
	FLOAT factors[4]{};
	UINT mask = 0;
	context->RSGetState(raster.GetAddressOf());
	context->OMGetBlendState(blend.GetAddressOf(), factors, &mask);
	context->PSGetSamplers(0, 1, sampler.GetAddressOf());
	context->PSGetShaderResources(0, 1, view.GetAddressOf());
	SetCullEnable(false);
	const UINT stride = sizeof(VERTEX_3D), offset = 0;
	context->IASetVertexBuffers(0, 1, m_Vertices.GetAddressOf(), &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	Shader_Set2DMatrix();
	MATERIAL material{};
	material.Ambient = material.Diffuse = { 1, 1, 1, 1 };
	Shader_SetMaterial(material);
	context->Draw(front, 0);
	// 画面には合成後の色が入っている。半透明の HUD をもう一度透かさない。
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	context->PSSetSamplers(0, 1, m_Clamp.GetAddressOf());
	context->PSSetShaderResources(0, 1, m_View.GetAddressOf());
	material.TextureEnable = TRUE;
	Shader_SetMaterial(material);
	context->Draw(topShadow - front, front);
	context->OMSetBlendState(blend.Get(), factors, mask);
	context->PSSetShaderResources(0, 1, view.GetAddressOf());
	context->PSSetSamplers(0, 1, sampler.GetAddressOf());
	material.TextureEnable = FALSE;
	Shader_SetMaterial(material);
	context->Draw(bottomShadow - topShadow, topShadow);
	context->Draw(back - bottomShadow, bottomShadow);
	context->Draw(topTrim - back, back);
	context->Draw(bottomTrim - topTrim, topTrim);
	context->Draw(used - bottomTrim, bottomTrim);
	context->RSSetState(raster.Get());
	context->IASetVertexBuffers(0, 1, previousBuffer.GetAddressOf(), &previousStride, &previousOffset);
	context->IASetPrimitiveTopology(topology);
}

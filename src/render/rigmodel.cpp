#include "render/rigmodel.h"
#include "core/debug_ostream.h"
#include "core/dx11.h"
#include <cstring>
#include <fstream>
#include <map>
#include <string>

// 調整用の値
static constexpr XMFLOAT4 RIM_COLOR{ 1.0f, 0.86f, 0.55f, 1.0f }; // 輪郭に少し足す金の照り返し
static constexpr float FILM_RADIUS = 15.7f; // 膜の半径（輪のモデルの単位）

template<class T>
static ID3D11Buffer* CreateStaticBuffer(const std::vector<T>& data, UINT bind)
{
	D3D11_BUFFER_DESC desc{};
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.ByteWidth = static_cast<UINT>(sizeof(T) * data.size());
	desc.BindFlags = bind;
	D3D11_SUBRESOURCE_DATA source{};
	source.pSysMem = data.data();
	ID3D11Buffer* buffer = nullptr;
	DirectXGetDevice()->CreateBuffer(&desc, &source, &buffer);
	return buffer;
}

RigModel::~RigModel()
{
	SAFE_RELEASE(m_Vertices);
	for (ID3D11Buffer*& indices : m_Indices) SAFE_RELEASE(indices);
}

std::shared_ptr<RigModel> RigModel::Share(const char* path)
{
	static std::map<std::string, std::weak_ptr<RigModel>> loaded;
	std::shared_ptr<RigModel> model = loaded[path].lock();
	if (!model) {
		model = std::make_shared<RigModel>();
		if (!model->Load(path)) hal::dout << "RigModel::Load failed: " << path << std::endl;
		loaded[path] = model;
	}
	return model;
}

bool RigModel::Load(const char* path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) return false;
	const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (!RigCalcRead(bytes, m_Data) || m_Data.Nodes.size() > SHADER_MAX_BONES || m_Data.Indices.empty()) return false;
	std::vector<SKINNED_VERTEX> vertices(m_Data.Vertices.size());
	for (size_t i = 0; i < vertices.size(); ++i) {
		const RIG_VERTEX& from = m_Data.Vertices[i];
		SKINNED_VERTEX& to = vertices[i];
		to = {};
		to.Position = XMFLOAT3(from.Position);
		to.Normal = XMFLOAT3(from.Normal);
		to.Bones[0] = from.Node;
		to.Weights[0] = 1.0f;
		to.Paint = XMFLOAT3(from.Paint);
		to.Surface = XMFLOAT3(from.Surface);
	}
	std::vector<unsigned> flipped = m_Data.Indices;
	for (size_t i = 0; i + 2 < flipped.size(); i += 3) std::swap(flipped[i + 1], flipped[i + 2]);
	m_Vertices = CreateStaticBuffer(vertices, D3D11_BIND_VERTEX_BUFFER);
	m_Indices[0] = CreateStaticBuffer(m_Data.Indices, D3D11_BIND_INDEX_BUFFER);
	m_Indices[1] = CreateStaticBuffer(flipped, D3D11_BIND_INDEX_BUFFER);
	return m_Vertices && m_Indices[0] && m_Indices[1];
}

void RigModel::Draw(const std::vector<ANIM_MATRIX>& globals, const XMMATRIX& world, const RIG_LOOK& look) const
{
	if (!IsLoaded() || globals.size() != m_Data.Nodes.size()) return;
	Shader_BeginSkinned();
	Shader_SetWorldMatrix(world);
	MATERIAL material{};
	material.Diffuse = RIM_COLOR;
	Shader_SetMaterial(material);
	SHADER_RIG rig{};
	rig.ClipA = look.ClipA;
	rig.ClipB = look.ClipB;
	rig.Mode = { look.Glow, look.EdgeWidth, 1.0f, 0.0f };
	Shader_SetRig(rig);
	SKINNED_BONES palette{};
	for (size_t i = 0; i < globals.size(); ++i) {
		// HLSL の行列は列優先で格納する。
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) palette.Matrices[i].m[column][row] = globals[i][row][column];
		}
	}
	Shader_SetSkinnedBones(palette);
	ID3D11DeviceContext* context = DirectXGetDeviceContext();
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	const UINT stride = sizeof(SKINNED_VERTEX), offset = 0;
	const bool mirrored = XMVectorGetX(XMMatrixDeterminant(world)) < 0.0f;
	context->IASetVertexBuffers(0, 1, &m_Vertices, &stride, &offset);
	context->IASetIndexBuffer(m_Indices[mirrored ? 1 : 0], DXGI_FORMAT_R32_UINT, 0);
	context->DrawIndexed(static_cast<UINT>(m_Data.Indices.size()), 0, 0);
	Shader_SetRig({});
	Shader_Begin();
}

PortalFilm::~PortalFilm()
{
	SAFE_RELEASE(m_Quad);
	SAFE_RELEASE(m_ReadDepth);
}

std::shared_ptr<PortalFilm> PortalFilm::Share()
{
	static std::weak_ptr<PortalFilm> shared;
	std::shared_ptr<PortalFilm> film = shared.lock();
	if (!film) {
		film = std::make_shared<PortalFilm>();
		if (!film->Create()) hal::dout << "PortalFilm::Create failed" << std::endl;
		shared = film;
	}
	return film;
}

bool PortalFilm::Create()
{
	// 四角い板の UV に輪の中の位置を入れ、丸い膜と模様はピクセルシェーダーで描く（shaders/portalFilm.hlsli）。
	const float r = FILM_RADIUS;
	const XMFLOAT3 normal{ 0.0f, 0.0f, 1.0f };
	const XMFLOAT4 white{ 1.0f, 1.0f, 1.0f, 1.0f };
	const std::vector<VERTEX_3D> quad{
		{ { -r, r, 0.0f }, normal, white, { -r, r } }, { { r, r, 0.0f }, normal, white, { r, r } },
		{ { -r, -r, 0.0f }, normal, white, { -r, -r } }, { { r, -r, 0.0f }, normal, white, { r, -r } } };
	m_Quad = CreateStaticBuffer(quad, D3D11_BIND_VERTEX_BUFFER);
	D3D11_DEPTH_STENCIL_DESC depth{};
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	DirectXGetDevice()->CreateDepthStencilState(&depth, &m_ReadDepth);
	return m_Quad && m_ReadDepth;
}

void PortalFilm::Draw(const PORTAL_FILM_LOOK& look) const
{
	if (!m_Quad || !m_ReadDepth) return;
	Shader_Begin();
	Shader_SetWorldMatrix(look.World);
	MATERIAL material{};
	material.Diffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
	Shader_SetMaterial(material);
	SHADER_RIG rig{};
	rig.ClipA = { look.Seconds, look.SpinRate, look.Hole, look.Omen };
	rig.Mode = { 1.0f, 0.0f, 0.0f, look.Front ? 1.0f : 2.0f };
	Shader_SetRig(rig);
	Shader_SetLightEnable(false);
	ID3D11DeviceContext* context = DirectXGetDeviceContext();
	ID3D11DepthStencilState* previous = nullptr;
	UINT reference = 0;
	context->OMGetDepthStencilState(&previous, &reference);
	context->OMSetDepthStencilState(m_ReadDepth, 0);
	SetCullEnable(false);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	const UINT stride = sizeof(VERTEX_3D), offset = 0;
	context->IASetVertexBuffers(0, 1, &m_Quad, &stride, &offset);
	context->Draw(4, 0);
	SetCullEnable(true);
	context->OMSetDepthStencilState(previous, reference);
	SAFE_RELEASE(previous);
	Shader_SetLightEnable(true);
	Shader_SetRig({});
}

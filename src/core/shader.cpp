/*==============================================================================

   シェーダー [shader.cpp]
                                                         Author : Youhei Sato
                                                         Date   : 2025/05/15
--------------------------------------------------------------------------------
   授業のひな形（DX21）をもとに、3D用に World / View / Projection・
   マテリアル・ライトを渡せるように拡張したもの
==============================================================================*/
#include "core/shader.h"
#include "core/errorbox.h"
#include "core/debug_ostream.h"
#include <fstream>
#include <vector>


static ID3D11VertexShader* g_pVertexShader = nullptr;
static ID3D11InputLayout* g_pInputLayout = nullptr;
static ID3D11VertexShader* g_pSkinnedVertexShader = nullptr;
static ID3D11InputLayout* g_pSkinnedInputLayout = nullptr;
static ID3D11PixelShader* g_pPixelShader = nullptr;
static ID3D11SamplerState* g_SamplerState = nullptr;

// 定数バッファ（番号は shaderCommon.hlsli の register(b0)〜(b6) と合わせる）
static ID3D11Buffer* g_pWorldBuffer = nullptr;		// b0
static ID3D11Buffer* g_pViewBuffer = nullptr;		// b1
static ID3D11Buffer* g_pProjectionBuffer = nullptr;	// b2
static ID3D11Buffer* g_pMaterialBuffer = nullptr;	// b3
static LIGHT g_Light = {};	// 最後に設定したライト（Shader_SetLightEnable で Enable だけを変えて送り直す）
static ID3D11Buffer* g_pLightBuffer = nullptr;		// b4
static ID3D11Buffer* g_pSkinnedBoneBuffer = nullptr;	// b5
static ID3D11Buffer* g_pFogBuffer = nullptr;		// b6
static ID3D11Buffer* g_pRigBuffer = nullptr;	// b7：部品のモデルと輪の膜
static XMFLOAT4X4 g_View{}, g_InverseView{};
static XMFLOAT2 g_ProjectionScale{};
static XMFLOAT3 g_Eye = {};	// 最後に設定したビュー行列のカメラの位置（霧の距離を測る）

// b6 に送る霧（shaderCommon.hlsli の FogBuffer と並びを合わせる）
struct FOG_BUFFER
{
	XMFLOAT4 Color;	// rgb：霧の色、w：いちばん遠くで寄せる割合
	XMFLOAT4 Eye;	// xyz：カメラの位置、w：霧がいちばん濃くなる距離
	XMFLOAT4 Tone;	// x：ガンマ、y：赤い光の強さ、z：赤い光が弱まる距離（子供部屋のときはマップの広さの倍率）、w：子供部屋の描き方（SHADER_TOY_MODE）
};

// 注意！初期化で外部から設定されるもの。Release不要。
static ID3D11Device* g_pDevice = nullptr;
static ID3D11DeviceContext* g_pContext = nullptr;

// 2D描画で、ビューポート全体に当てはめる座標の幅と高さ
static float g_2DWidth = (float)SCREEN_WIDTH;
static float g_2DHeight = (float)SCREEN_HEIGHT;


// 事前コンパイル済みシェーダー（.cso）をまるごと読み込む
static bool LoadShaderFile(const char* filename, std::vector<unsigned char>& binary)
{
	std::ifstream ifs(filename, std::ios::binary);
	if (!ifs) {
		return false;
	}

	ifs.seekg(0, std::ios::end); // ファイルポインタを末尾に移動
	std::streamsize filesize = ifs.tellg(); // ファイルポインタの位置を取得（つまりファイルサイズ）
	ifs.seekg(0, std::ios::beg); // ファイルポインタを先頭に戻す

	binary.resize((size_t)filesize);
	ifs.read((char*)binary.data(), filesize); // バイナリデータを読み込む
	return true;
}

// 定数バッファを作る
static ID3D11Buffer* CreateConstantBuffer(UINT size)
{
	D3D11_BUFFER_DESC buffer_desc{};
	buffer_desc.ByteWidth = size; // バッファのサイズ（16の倍数）
	buffer_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER; // バインドフラグ

	ID3D11Buffer* buffer = nullptr;
	g_pDevice->CreateBuffer(&buffer_desc, nullptr, &buffer);
	return buffer;
}

// 行列を転置して定数バッファにセットする（HLSL側は列優先で受け取るため）
static void SetMatrixBuffer(ID3D11Buffer* buffer, const XMMATRIX& matrix)
{
	XMFLOAT4X4 transpose;
	XMStoreFloat4x4(&transpose, XMMatrixTranspose(matrix));
	g_pContext->UpdateSubresource(buffer, 0, nullptr, &transpose, 0, 0);
}


bool Shader_Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext)
{
	HRESULT hr; // 戻り値格納用

	// デバイスとデバイスコンテキストのチェック
	if (!pDevice || !pContext) {
		hal::dout << "Shader_Initialize() : 与えられたデバイスかコンテキストが不正です" << std::endl;
		return false;
	}

	// デバイスとデバイスコンテキストの保存
	g_pDevice = pDevice;
	g_pContext = pContext;


	// 事前コンパイル済み頂点シェーダーの読み込み
	std::vector<unsigned char> vsbinary;
	if (!LoadShaderFile("shaderVertex3D.cso", vsbinary)) {
		ErrorBoxShow(nullptr, "頂点シェーダーの読み込みに失敗しました\n\nshaderVertex3D.cso", "エラー");
		return false;
	}

	// 頂点シェーダーの作成
	hr = g_pDevice->CreateVertexShader(vsbinary.data(), vsbinary.size(), nullptr, &g_pVertexShader);
	if (FAILED(hr)) {
		hal::dout << "Shader_Initialize() : 頂点シェーダーの作成に失敗しました" << std::endl;
		return false;
	}


	// 頂点レイアウトの定義（VERTEX_3D の並びと合わせる）
	D3D11_INPUT_ELEMENT_DESC layout[] = {
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,		0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,		0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT,	0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,			0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	UINT num_elements = ARRAYSIZE(layout); // 配列の要素数を取得

	// 頂点レイアウトの作成
	hr = g_pDevice->CreateInputLayout(layout, num_elements, vsbinary.data(), vsbinary.size(), &g_pInputLayout);
	if (FAILED(hr)) {
		hal::dout << "Shader_Initialize() : 頂点レイアウトの作成に失敗しました" << std::endl;
		return false;
	}


	// スキニング用は頂点シェーダーとレイアウトだけを切り替える。
	std::vector<unsigned char> skinnedBinary;
	if (!LoadShaderFile("shaderVertex3DSkinned.cso", skinnedBinary)) {
		ErrorBoxShow(nullptr, "頂点シェーダーの読み込みに失敗しました\n\nshaderVertex3DSkinned.cso", "エラー");
		return false;
	}
	D3D11_INPUT_ELEMENT_DESC skinnedLayout[] = {
		layout[0], layout[1],
		{ "BLENDINDICES", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "BLENDWEIGHT",  0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR", 1, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	if (FAILED(g_pDevice->CreateVertexShader(skinnedBinary.data(), skinnedBinary.size(), nullptr, &g_pSkinnedVertexShader))
		|| FAILED(g_pDevice->CreateInputLayout(skinnedLayout, ARRAYSIZE(skinnedLayout), skinnedBinary.data(),
			skinnedBinary.size(), &g_pSkinnedInputLayout))) {
		hal::dout << "Shader_Initialize() : スキニング用の頂点シェーダーかレイアウトの作成に失敗しました" << std::endl;
		return false;
	}

	// 事前コンパイル済みピクセルシェーダーの読み込み
	std::vector<unsigned char> psbinary;
	if (!LoadShaderFile("shaderPixel3D.cso", psbinary)) {
		ErrorBoxShow(nullptr, "ピクセルシェーダーの読み込みに失敗しました\n\nshaderPixel3D.cso", "エラー");
		return false;
	}

	// ピクセルシェーダーの作成
	hr = g_pDevice->CreatePixelShader(psbinary.data(), psbinary.size(), nullptr, &g_pPixelShader);
	if (FAILED(hr)) {
		hal::dout << "Shader_Initialize() : ピクセルシェーダーの作成に失敗しました" << std::endl;
		return false;
	}


	// 定数バッファの作成
	g_pWorldBuffer = CreateConstantBuffer(sizeof(XMFLOAT4X4));
	g_pViewBuffer = CreateConstantBuffer(sizeof(XMFLOAT4X4));
	g_pProjectionBuffer = CreateConstantBuffer(sizeof(XMFLOAT4X4));
	g_pMaterialBuffer = CreateConstantBuffer(sizeof(MATERIAL));
	g_pLightBuffer = CreateConstantBuffer(sizeof(LIGHT));
	g_pSkinnedBoneBuffer = CreateConstantBuffer(sizeof(SKINNED_BONES));
	g_pFogBuffer = CreateConstantBuffer(sizeof(FOG_BUFFER));
	g_pRigBuffer = CreateConstantBuffer(sizeof(SHADER_RIG));
	if (!g_pWorldBuffer || !g_pViewBuffer || !g_pProjectionBuffer || !g_pMaterialBuffer || !g_pLightBuffer || !g_pSkinnedBoneBuffer || !g_pFogBuffer || !g_pRigBuffer) {
		hal::dout << "Shader_Initialize() : 定数バッファの作成に失敗しました" << std::endl;
		return false;
	}

	// 初期値（単位行列・白いマテリアル・ライトなし）
	Shader_SetWorldMatrix(XMMatrixIdentity());
	Shader_SetViewMatrix(XMMatrixIdentity());
	Shader_SetProjectionMatrix(XMMatrixIdentity());

	MATERIAL material{};
	material.Diffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
	material.Ambient = { 1.0f, 1.0f, 1.0f, 1.0f };
	Shader_SetMaterial(material);

	LIGHT light{};
	Shader_SetLight(light);
	Shader_SetFog({});
	Shader_SetRig({});


	// サンプラーステート設定
	D3D11_SAMPLER_DESC samplerDesc = {};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.MipLODBias = 0;
	samplerDesc.MaxAnisotropy = 16;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	samplerDesc.MinLOD = 0;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	g_pDevice->CreateSamplerState(&samplerDesc, &g_SamplerState);

	g_pContext->PSSetSamplers(0, 1, &g_SamplerState);

	return true;
}

void Shader_Finalize()
{
	SAFE_RELEASE(g_SamplerState);
	SAFE_RELEASE(g_pFogBuffer);
	SAFE_RELEASE(g_pRigBuffer);
	SAFE_RELEASE(g_pSkinnedBoneBuffer);
	SAFE_RELEASE(g_pSkinnedInputLayout);
	SAFE_RELEASE(g_pSkinnedVertexShader);
	SAFE_RELEASE(g_pLightBuffer);
	SAFE_RELEASE(g_pMaterialBuffer);
	SAFE_RELEASE(g_pProjectionBuffer);
	SAFE_RELEASE(g_pViewBuffer);
	SAFE_RELEASE(g_pWorldBuffer);
	SAFE_RELEASE(g_pPixelShader);
	SAFE_RELEASE(g_pInputLayout);
	SAFE_RELEASE(g_pVertexShader);
}

void Shader_SetWorldMatrix(const DirectX::XMMATRIX& matrix)
{
	SetMatrixBuffer(g_pWorldBuffer, matrix);
}

void Shader_SetViewMatrix(const DirectX::XMMATRIX& matrix)
{
	SetMatrixBuffer(g_pViewBuffer, matrix);
	// ビュー行列の逆行列の平行移動が、カメラの位置
	const XMMATRIX inverse = XMMatrixInverse(nullptr, matrix);
	XMStoreFloat4x4(&g_View, matrix);
	XMStoreFloat4x4(&g_InverseView, inverse);
	XMStoreFloat3(&g_Eye, inverse.r[3]);
}

void Shader_GetBillboardCamera(XMMATRIX& view, XMMATRIX& inverse, XMFLOAT2& scale)
{
	view = XMLoadFloat4x4(&g_View);
	inverse = XMLoadFloat4x4(&g_InverseView);
	scale = g_ProjectionScale;
}

void Shader_SetProjectionMatrix(const DirectX::XMMATRIX& matrix)
{
	SetMatrixBuffer(g_pProjectionBuffer, matrix);
	g_ProjectionScale = { XMVectorGetX(matrix.r[0]), XMVectorGetY(matrix.r[1]) };
}

void Shader_Set2DMatrix()
{
	// 2Dはワールド・ビューを使わず、プロジェクションだけで画面のピクセル座標に合わせる
	Shader_SetWorldMatrix(XMMatrixIdentity());
	Shader_SetViewMatrix(XMMatrixIdentity());
	Shader_SetProjectionMatrix(XMMatrixOrthographicOffCenterLH(0.0f,
		g_2DWidth, g_2DHeight, 0.0f, 0.0f, 1.0f));
}

void Shader_Set2DSize(float width, float height)
{
	g_2DWidth = width;
	g_2DHeight = height;
}

void Shader_SetMaterial(const MATERIAL& material)
{
	g_pContext->UpdateSubresource(g_pMaterialBuffer, 0, nullptr, &material, 0, 0);
}

void Shader_SetLight(const LIGHT& light)
{
	g_Light = light;
	g_pContext->UpdateSubresource(g_pLightBuffer, 0, nullptr, &light, 0, 0);
}

void Shader_SetLightEnable(bool enable)
{
	g_Light.Enable = enable ? TRUE : FALSE;
	g_pContext->UpdateSubresource(g_pLightBuffer, 0, nullptr, &g_Light, 0, 0);
}

void Shader_SetFog(const FOG& fog)
{
	// 霧なしのときも、シェーダーで割る値（ガンマ・赤い光の距離）は 0 にしない
	const FOG_BUFFER buffer = {
		fog.Color,
		{ g_Eye.x, g_Eye.y, g_Eye.z, fog.Distance > 0.0f ? fog.Distance : 1.0f },
		{ fog.Gamma > 0.0f ? fog.Gamma : 1.0f, fog.GlowStrength, fog.GlowRadius > 0.0f ? fog.GlowRadius : 1.0f, 0.0f },
	};
	g_pContext->UpdateSubresource(g_pFogBuffer, 0, nullptr, &buffer, 0, 0);
}

void Shader_SetToyRoom(float scale, SHADER_TOY_MODE mode)
{
	// 霧の色の割合を 0 にして霧を掛けず、Tone.z に広さの倍率、Tone.w に描き方を入れる（ガンマは 1）
	const FOG_BUFFER buffer = {
		{ 0.0f, 0.0f, 0.0f, 0.0f },
		{ g_Eye.x, g_Eye.y, g_Eye.z, 1.0f },
		{ 1.0f, 0.0f, scale > 0.0f ? scale : 1.0f, (float)mode },
	};
	g_pContext->UpdateSubresource(g_pFogBuffer, 0, nullptr, &buffer, 0, 0);
}

void Shader_Begin()
{
	// 頂点シェーダーとピクセルシェーダーを描画パイプラインに設定
	g_pContext->VSSetShader(g_pVertexShader, nullptr, 0);
	g_pContext->PSSetShader(g_pPixelShader, nullptr, 0);

	// 頂点レイアウトを描画パイプラインに設定
	g_pContext->IASetInputLayout(g_pInputLayout);

	// 定数バッファを描画パイプラインに設定（b0〜b4。頂点・ピクセルの両方から見えるようにする）
	ID3D11Buffer* buffers[] = { g_pWorldBuffer, g_pViewBuffer, g_pProjectionBuffer, g_pMaterialBuffer, g_pLightBuffer };
	g_pContext->VSSetConstantBuffers(0, ARRAYSIZE(buffers), buffers);
	g_pContext->PSSetConstantBuffers(0, ARRAYSIZE(buffers), buffers);
	g_pContext->PSSetConstantBuffers(6, 1, &g_pFogBuffer);	// b6 の霧はピクセルシェーダーだけが使う
	g_pContext->VSSetConstantBuffers(7, 1, &g_pRigBuffer);
	g_pContext->PSSetConstantBuffers(7, 1, &g_pRigBuffer);
}

void Shader_BeginSkinned()
{
	g_pContext->VSSetShader(g_pSkinnedVertexShader, nullptr, 0);
	g_pContext->IASetInputLayout(g_pSkinnedInputLayout);
	g_pContext->VSSetConstantBuffers(5, 1, &g_pSkinnedBoneBuffer);
}

void Shader_SetRig(const SHADER_RIG& rig)
{
	g_pContext->UpdateSubresource(g_pRigBuffer, 0, nullptr, &rig, 0, 0);
}

void Shader_SetSkinnedBones(const SKINNED_BONES& bones)
{
	g_pContext->UpdateSubresource(g_pSkinnedBoneBuffer, 0, nullptr, &bones, 0, 0);
}

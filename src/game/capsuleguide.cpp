#include "game/capsuleguide.h"
#include "core/gametime.h"
#include "core/mathutil.h"
#include "core/shader.h"
#include "game/armcapsule.h"
#include "game/camera.h"
#include "game/fightermanager.h"
#include "game/stage.h"
#include "game/strongestcapsule.h"
#include "render/number2d.h"
#include "render/text2d.h"
#include <float.h>
#include <math.h>
#include <stdio.h>

//------------------------------------------------------------------------------
//	調整用の値（床の矢印。長さはワールドの m）
//------------------------------------------------------------------------------
static constexpr float ARROW_ROOT = 0.45f;			// 足元から矢印の根元まで（体に重ならないように離す）
static constexpr float ARROW_LIFT = 0.04f;			// 床から浮かせる高さ（床と重ならないように）
static constexpr float SHAFT_WIDTH_NEAR = 0.26f;	// 近いカプセルへの棒の幅
static constexpr float SHAFT_WIDTH_FAR = 0.10f;		// 遠いカプセルへの棒の幅
static constexpr float HEAD_WIDTH_RATE = 2.2f;		// 頭の幅（棒の幅に対する割合）
static constexpr float HEAD_RATE = 0.36f;			// 頭の長さ（矢印の長さに対する割合）
static constexpr float GAP_RATE = 0.08f;			// 区画の間の空白（矢印の長さに対する割合）
static constexpr float OUTLINE = 0.025f;			// 暗い縁の太さ
static constexpr XMFLOAT4 OUTLINE_COLOR{ 0.02f, 0.04f, 0.08f, 0.6f };	// 暗い縁の色
static constexpr float LIT_WHITE = 0.35f;			// 光っている区画の、腕の色に混ぜる白の割合
static constexpr float LIT_ALPHA = 0.95f;			// 光っている区画の濃さ
static constexpr float UNLIT_SHADE = 0.8f;			// 光っていない区画の明るさ
static constexpr float UNLIT_ALPHA = 0.7f;			// 光っていない区画の濃さ
static constexpr float FLOOR_SEARCH_DEPTH = 5.0f;	// 足元からこれより下にしか床がなければ、矢印を出さない
static constexpr float FLOOR_SEARCH_RISE = 0.1f;	// 足元の床を探し始める、足元からの高さ
static constexpr float FLOOR_STEP = 0.6f;			// 足元の床との高さの差がこれ以内なら、矢印をその高さに合わせる
static constexpr float MAX_SLOPE = 1.0f;				// 区画の両端の傾き（高さ÷長さ）がこれを超えたら、坂ではなく段差とみなして水平に置く

//------------------------------------------------------------------------------
//	調整用の値（アイコンと距離。1280×720 の座標のピクセル）
//------------------------------------------------------------------------------
static constexpr XMFLOAT4 WHITE{ 1.0f, 1.0f, 1.0f, 1.0f };
static constexpr XMFLOAT4 PLATE_COLOR{ 0.02f, 0.05f, 0.1f, 0.72f };	// アイコンの後ろの丸い台の色（腕パネルと同じ暗い青）
static constexpr float LABEL_HEIGHT = 0.5f;			// 矢印の先からアイコンの中心までの高さ（ワールドの m）
static constexpr float BACK_LABEL_HEIGHT = 0.35f;	// 矢印がカメラの方を向くときの、アイコンの中心の高さ（低くして、横へずらす）
static constexpr float BACK_LABEL_SIDE = 0.45f;		// 矢印がカメラの方を向くときに、アイコンを画面の右へずらす長さ（足と矢印に重ねない）
static constexpr float BACK_LABEL_START = 0.92f;		// カメラの方へどれだけ向いたら（真後ろで 1）ずらし始めるか
static constexpr float BACK_LABEL_END = 0.98f;		// ずらしきる向き
static constexpr float ICON_NEAR = 52.0f;			// 近いカプセルのアイコンの大きさ
static constexpr float ICON_FAR = 34.0f;			// 遠いカプセルのアイコンの大きさ
static constexpr float PLATE_RATE = 0.64f;			// 丸い台の半径（アイコンの大きさに対する割合）
static constexpr float TEXT_NEAR = 24.0f;			// 近いカプセルの距離の文字画像の高さ（ロックオンの距離と同じ）
static constexpr float TEXT_FAR = 22.0f;			// 遠いカプセルの距離の文字画像の高さ
static constexpr float TEXT_OUTLINE = 2.0f;			// 文字の縁取りの太さ
static constexpr float BUSY_DIM = 0.35f;			// 真ん中に「たおした！+1」が出ている間の濃さ

//------------------------------------------------------------------------------
//	調整用の値（最強カプセル。1280×720 の座標のピクセル）
//------------------------------------------------------------------------------
static constexpr float STRONGEST_BODY_HEIGHT = 0.9f;	// 画面の中かどうかと向きを決める、カプセルの床からの高さ（ワールドの m）
static constexpr float STRONGEST_ANCHOR_HEIGHT = 2.3f;	// 画面の中のとき、距離の文字の下端を合わせる床からの高さ（ワールドの m）
static constexpr float STRONGEST_MARGIN = 85.0f;	// 内側の枠：画面の左右の端からの距離
static constexpr float STRONGEST_TOP = 150.0f;		// 内側の枠：画面の上の端からの距離（時計の台・KO 数の下）
static constexpr float STRONGEST_BOTTOM = 190.0f;	// 内側の枠：画面の下の端からの距離（腕パネル・自分の % の上）
static constexpr float STRONGEST_ICON = 56.0f;		// アイコンの大きさ
static constexpr float STRONGEST_PLATE = 36.0f;		// 丸い台の半径
static constexpr float STRONGEST_RING = 4.0f;		// 台のまわりの金色の輪の太さ
static constexpr float STRONGEST_TEXT = 28.0f;		// 距離の文字画像の高さ
static constexpr float STRONGEST_ARROW_GAP = 5.0f;	// 輪から向きの矢印まで
static constexpr float STRONGEST_ARROW_LENGTH = 24.0f;	// 向きの矢印の長さ
static constexpr float STRONGEST_ARROW_WIDTH = 38.0f;	// 向きの矢印の根元の幅
static constexpr float PULSE_HZ = 1.6f;				// 画面の外のとき、1秒に脈打つ回数
static constexpr float PULSE_SCALE = 0.16f;			// 脈打って大きくなる割合

static constexpr int VERTICES_PER_ARROW = 2 * (2 * 6 + 3);	// 矢印1本の頂点（縁と色で2回、棒は四角2つ・頭は三角）
static constexpr int MAX_VERTICES = ArmCapsuleCalc::CAPACITY * VERTICES_PER_ARROW;

static XMFLOAT4 WithAlpha(const XMFLOAT4& color, float alpha) { return { color.x, color.y, color.z, color.w * alpha }; }

// 塗りつぶした円を、1ピクセルの横線を重ねて描く。
static void DrawDisc(float x, float y, float radius, const XMFLOAT4& color)
{
	RECT2D rows[NUMBER2D_MAX_RECTS];
	int count = 0;
	for (float offset = -radius + 0.5f; offset < radius && count < NUMBER2D_MAX_RECTS; offset += 1.0f) {
		const float half = sqrtf(radius * radius - offset * offset);
		rows[count++] = { x - half, y + offset - 0.5f, half * 2.0f, 1.0f };
	}
	Number2DDrawRects(rows, count, color);
}

static void DrawDistance(float meters, float x, float top, float height, const XMFLOAT4& color)
{
	char text[16];
	snprintf(text, sizeof(text), "%dm", static_cast<int>(meters + 0.5f));
	Text2DDrawOutlined(Text2DCreate(text, TEXT2D_FONT_BOLD), x, top, height, GLYPH_ALIGN_CENTER, color, TEXT_OUTLINE);
}

void CapsuleGuide::Initialize(const Stage& stage, const FighterManager& fighters, const ArmManager* arms, const Camera* cameras,
	const ArmCapsule& capsules, const StrongestCapsule& strongest)
{
	m_Stage = &stage;
	m_Fighters = &fighters;
	m_Arms = arms;
	m_Cameras = cameras;
	m_Capsules = &capsules;
	m_Strongest = &strongest;
	for (int type = 0; type < ARM_TYPE_COUNT; ++type) {
		const char* file = ArmGetIconFile(static_cast<ARM_TYPE>(type));
		m_Icons[type] = file != nullptr ? Text2DLoadImage(file) : -1; // 腕パネルと同じ画像を使い回す
	}
	D3D11_BUFFER_DESC buffer{};
	buffer.Usage = D3D11_USAGE_DYNAMIC;
	buffer.ByteWidth = sizeof(VERTEX_3D) * MAX_VERTICES;
	buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	DirectXGetDevice()->CreateBuffer(&buffer, nullptr, &m_Vertices);
	D3D11_DEPTH_STENCIL_DESC depth{};
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	DirectXGetDevice()->CreateDepthStencilState(&depth, &m_ReadDepth);
	Reset();
}

void CapsuleGuide::Reset()
{
	m_Calc.Reset();
	m_Slot = -1;
	m_Seconds = 0.0f;
}

void CapsuleGuide::Finalize()
{
	SAFE_RELEASE(m_Vertices);
	SAFE_RELEASE(m_ReadDepth);
	m_Slot = -1;
}

void CapsuleGuide::Update(int slot, bool showFloor)
{
	if (slot != m_Slot) Reset();
	m_Slot = slot;
	const float dt = GameTimeGetDeltaTime();
	m_Seconds += dt;
	const Fighter& fighter = m_Fighters->GetFighter(slot);
	const XMFLOAT3 feet = fighter.GetPosition(), eye = m_Cameras[slot].GetPosition();
	m_Feet = { feet.x, feet.y, feet.z };
	const ArmManager& arms = m_Arms[slot];
	const bool bare = arms.GetType(0) == ARM_TYPE_NONE || arms.GetType(1) == ARM_TYPE_NONE;
	// 空中では真下の床に出す。床がない所（場外）では消す。
	const bool ground = StageCalcFindLanding(m_Stage->GetStage(), feet.x, feet.z, feet.y + FLOOR_SEARCH_RISE, feet.y - FLOOR_SEARCH_DEPTH, m_FloorY, 0.0f);
	m_Calc.Update(m_Feet, { eye.x, eye.y, eye.z }, m_Capsules->GetItems(),
		showFloor && bare && ground && fighter.IsActive() && !fighter.IsHeld(), dt);
	if (!ground) m_Calc.Reset();
}

float CapsuleGuide::FloorHeight(float x, float z) const
{
	// 坂の先ほど高さが変わるので、足元から離れるほど許す差を広げる。
	const float limit = fmaxf(FLOOR_STEP, hypotf(x - m_Feet.X, z - m_Feet.Z) * MAX_SLOPE);
	float height = 0.0f;
	const bool found = StageCalcFindLanding(m_Stage->GetStage(), x, z, m_FloorY + limit, m_FloorY - limit, height, 0.0f);
	// 高い箱の中の点では箱の上面が返るので、足元との差も確かめる。
	return found && fabsf(height - m_FloorY) <= limit ? height : m_FloorY;
}

void CapsuleGuide::DrawFloor() const
{
	const int arrowCount = m_Calc.GetCount();
	if (m_Slot < 0 || arrowCount == 0 || !m_Vertices || !m_ReadDepth) return;
	ID3D11DeviceContext* context = DirectXGetDeviceContext();
	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(context->Map(m_Vertices, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
	VERTEX_3D* vertices = static_cast<VERTEX_3D*>(mapped.pData);
	int n = 0;
	const int lit = m_Calm ? CapsuleGuideCalc::SEGMENTS : CapsuleGuideCalc::CalcLitSegment(m_Seconds);
	for (int i = 0; i < arrowCount; ++i) {
		const CAPSULE_GUIDE_ARROW& arrow = m_Calc.GetArrow(i);
		const float length = arrow.Length - ARROW_ROOT;
		const float gap = length * GAP_RATE, head = length * HEAD_RATE;
		const float shaft = (length - head - gap * 2.0f) * 0.5f;
		const float half = Lerp(SHAFT_WIDTH_FAR, SHAFT_WIDTH_NEAR, arrow.Nearness) * 0.5f;
		// 足元から along だけ先の床の高さと、右へ side だけずらした点。
		const auto floor = [&](float along) { return FloorHeight(m_Feet.X + arrow.DirX * along, m_Feet.Z + arrow.DirZ * along); };
		const auto point = [&](float along, float side, float y, const XMFLOAT4& color) {
			const VERTEX_3D vertex{ { m_Feet.X + arrow.DirX * along + arrow.DirZ * side, y + ARROW_LIFT, m_Feet.Z + arrow.DirZ * along - arrow.DirX * side },
				{ 0.0f, 1.0f, 0.0f }, color, { 0.0f, 0.0f } };
			return vertex;
		};
		for (int pass = 0; pass < 2; ++pass) {
			const float grow = pass == 0 ? OUTLINE : 0.0f;
			for (int segment = 0; segment < CapsuleGuideCalc::SEGMENTS; ++segment) {
				// 「光と揺れをおさえる」なら、どの区画も同じ明るさで出し続ける。
				const bool bright = lit == segment || lit == CapsuleGuideCalc::SEGMENTS;
				const XMFLOAT4 theme = ARM_THEME_COLORS[arrow.Type];
				XMFLOAT4 color = OUTLINE_COLOR;
				if (pass == 1) {
					color = bright
						? XMFLOAT4{ Lerp(theme.x, 1.0f, LIT_WHITE), Lerp(theme.y, 1.0f, LIT_WHITE), Lerp(theme.z, 1.0f, LIT_WHITE), LIT_ALPHA }
						: XMFLOAT4{ theme.x * UNLIT_SHADE, theme.y * UNLIT_SHADE, theme.z * UNLIT_SHADE, UNLIT_ALPHA };
				}
				color.w *= arrow.Alpha;
				const float from = ARROW_ROOT + segment * (shaft + gap) - grow;
				const bool isHead = segment == CapsuleGuideCalc::SEGMENTS - 1;
				const float to = isHead ? arrow.Length + grow * 2.0f : from + shaft + grow * 2.0f;
				// 坂には沿わせる。段差をまたぐ区画は、壁のように立たないよう高い方の面に水平に置く。
				float fromY = floor(from), toY = floor(to);
				if (fabsf(toY - fromY) > (to - from) * MAX_SLOPE) fromY = toY = fmaxf(fromY, toY);
				// 裏から見た面は描かれないので、上から見て時計回りに並べる。
				if (!isHead) {
					const float side = half + grow;
					const VERTEX_3D a = point(from, -side, fromY, color), b = point(to, -side, toY, color);
					const VERTEX_3D c = point(to, side, toY, color), d = point(from, side, fromY, color);
					vertices[n++] = a; vertices[n++] = b; vertices[n++] = c;
					vertices[n++] = a; vertices[n++] = c; vertices[n++] = d;
				}
				else {
					const float side = half * HEAD_WIDTH_RATE + grow * 2.0f;
					vertices[n++] = point(from, -side, fromY, color);
					vertices[n++] = point(to, 0.0f, toY, color);
					vertices[n++] = point(from, side, fromY, color);
				}
			}
		}
	}
	context->Unmap(m_Vertices, 0);

	Shader_Begin();
	Shader_SetWorldMatrix(XMMatrixIdentity());
	MATERIAL material{};
	material.Diffuse = material.Ambient = WHITE;
	Shader_SetMaterial(material);
	Shader_SetLightEnable(false);
	const UINT stride = sizeof(VERTEX_3D), offset = 0;
	context->IASetVertexBuffers(0, 1, &m_Vertices, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->OMSetDepthStencilState(m_ReadDepth, 0);
	context->Draw(n, 0);
	SetDepthEnable(true);
	Shader_SetLightEnable(true);
}

void CapsuleGuide::DrawHud(bool centerBusy) const
{
	if (m_Slot < 0) return;
	const float dim = centerBusy ? BUSY_DIM : 1.0f;
	DrawArrowLabels(dim);
	DrawStrongest(dim);
}

void CapsuleGuide::DrawArrowLabels(float dim) const
{
	const XMFLOAT3 eye = m_Cameras[m_Slot].GetPosition();
	const float yaw = m_Cameras[m_Slot].GetYaw();
	const float backX = eye.x - m_Feet.X, backZ = eye.z - m_Feet.Z;
	const float backLength = fmaxf(hypotf(backX, backZ), 0.01f);
	for (int i = 0; i < m_Calc.GetCount(); ++i) {
		const CAPSULE_GUIDE_ARROW& arrow = m_Calc.GetArrow(i);
		const float x = m_Feet.X + arrow.DirX * arrow.Length, z = m_Feet.Z + arrow.DirZ * arrow.Length;
		const float toCamera = (arrow.DirX * backX + arrow.DirZ * backZ) / backLength;
		const float back = SmoothStep01(Saturate((toCamera - BACK_LABEL_START) / (BACK_LABEL_END - BACK_LABEL_START)));
		const float side = BACK_LABEL_SIDE * back;
		const XMFLOAT3 label{ x + cosf(yaw) * side, FloorHeight(x, z) + Lerp(LABEL_HEIGHT, BACK_LABEL_HEIGHT, back), z - sinf(yaw) * side };
		XMFLOAT2 screen;
		// 壁際などでカメラが寄り、矢印の先がカメラの後ろになったら出さない。
		if (!m_Cameras[m_Slot].WorldToScreen(label, &screen)) continue;
		const float alpha = arrow.Alpha * dim;
		const float icon = Lerp(ICON_FAR, ICON_NEAR, arrow.Nearness);
		const float plate = icon * PLATE_RATE;
		DrawDisc(screen.x, screen.y, plate, WithAlpha(PLATE_COLOR, alpha));
		const XMFLOAT4 color = WithAlpha(ARM_THEME_COLORS[arrow.Type], alpha);
		Text2DDraw(m_Icons[arrow.Type], screen.x, screen.y - icon * 0.5f, icon, GLYPH_ALIGN_CENTER, color);
		DrawDistance(arrow.Distance, screen.x, screen.y + plate, Lerp(TEXT_FAR, TEXT_NEAR, arrow.Nearness), color);
	}
}

void CapsuleGuide::DrawStrongest(float dim) const
{
	if (!m_Strongest->IsActive()) return;
	const Camera& camera = m_Cameras[m_Slot];
	const VEC3 p = m_Strongest->GetPosition();
	const XMFLOAT3 target{ p.X, p.Y + STRONGEST_BODY_HEIGHT, p.Z };
	const float centerX = SCREEN_WIDTH * 0.5f, centerY = SCREEN_HEIGHT * 0.5f;
	XMFLOAT2 screen;
	float dirX, dirY;
	bool inside = false;
	if (camera.WorldToScreen(target, &screen)) {
		inside = screen.x >= STRONGEST_MARGIN && screen.x <= SCREEN_WIDTH - STRONGEST_MARGIN
			&& screen.y >= STRONGEST_TOP && screen.y <= SCREEN_HEIGHT - STRONGEST_BOTTOM;
		dirX = screen.x - centerX;
		dirY = screen.y - centerY;
	}
	else {
		// カメラの後ろ：左右だけで向きを決め、ちょうど真後ろなら下を指す。
		const XMFLOAT3 eye = camera.GetPosition();
		const float yaw = camera.GetYaw();
		dirX = (target.x - eye.x) * cosf(yaw) - (target.z - eye.z) * sinf(yaw);
		dirY = fabsf(dirX) < 0.01f ? 1.0f : 0.0f;
	}
	const XMFLOAT4 gold = WithAlpha(ARM_THEME_COLORS[ARM_TYPE_STRONGEST], dim);
	float scale = 1.0f;
	XMFLOAT2 anchor;
	if (inside && camera.WorldToScreen({ p.X, p.Y + STRONGEST_ANCHOR_HEIGHT, p.Z }, &anchor)) {
		// 距離の文字の下端がカプセルのすぐ上に来るように置く。画面の上の時計には重ねない。
		screen = { anchor.x, fmaxf(anchor.y - STRONGEST_TEXT - STRONGEST_RING - STRONGEST_PLATE, STRONGEST_TOP) };
	}
	else {
		const float length = sqrtf(dirX * dirX + dirY * dirY);
		if (length <= 0.0f) return;
		dirX /= length;
		dirY /= length;
		// 画面の端の表示（時計・自分の % など）より内側の枠の上に置く。
		const float halfW = centerX - STRONGEST_MARGIN, halfH = centerY - (dirY < 0.0f ? STRONGEST_TOP : STRONGEST_BOTTOM);
		const float reach = fminf(fabsf(dirX) > 0.0001f ? halfW / fabsf(dirX) : FLT_MAX, fabsf(dirY) > 0.0001f ? halfH / fabsf(dirY) : FLT_MAX);
		screen = { centerX + dirX * reach, centerY + dirY * reach };
		if (!m_Calm) scale += PULSE_SCALE * (0.5f + 0.5f * sinf(m_Seconds * PULSE_HZ * XM_2PI));
		// 先の尖った三角（4つ目の角は先と同じ）。裏向きの面は描かれないので、角の並びを逆にしたものも描く。
		const float root = (STRONGEST_PLATE + STRONGEST_RING + STRONGEST_ARROW_GAP) * scale, tip = root + STRONGEST_ARROW_LENGTH * scale;
		const float baseX = screen.x + dirX * root, baseY = screen.y + dirY * root;
		const float tipX = screen.x + dirX * tip, tipY = screen.y + dirY * tip;
		const float sideX = -dirY * STRONGEST_ARROW_WIDTH * 0.5f * scale, sideY = dirX * STRONGEST_ARROW_WIDTH * 0.5f * scale;
		const QUAD2D arrows[] = {
			{ { baseX + sideX, tipX, baseX - sideX, tipX }, { baseY + sideY, tipY, baseY - sideY, tipY } },
			{ { baseX - sideX, tipX, baseX + sideX, tipX }, { baseY - sideY, tipY, baseY + sideY, tipY } },
		};
		Number2DDrawQuads(arrows, 2, gold);
	}
	const float icon = STRONGEST_ICON * scale, plate = STRONGEST_PLATE * scale, ring = plate + STRONGEST_RING * scale;
	DrawDisc(screen.x, screen.y, ring, gold);
	DrawDisc(screen.x, screen.y, plate, { PLATE_COLOR.x, PLATE_COLOR.y, PLATE_COLOR.z, dim }); // 金色の光の柱に重なっても読めるよう、台は透かさない
	Text2DDraw(m_Icons[ARM_TYPE_STRONGEST], screen.x, screen.y - icon * 0.5f, icon, GLYPH_ALIGN_CENTER, gold);
	const XMFLOAT3 feet = m_Fighters->GetFighter(m_Slot).GetPosition();
	DrawDistance(Vec3Length(Vec3Sub(p, { feet.x, feet.y, feet.z })), screen.x, screen.y + ring, STRONGEST_TEXT * scale, gold);
}

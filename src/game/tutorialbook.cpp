#include "game/tutorialbook.h"
#include "audio/se.h"
#include "game/codex_menu.h"
#include "render/number2d.h"
#include "render/text2d.h"
#include <algorithm>
#include <cmath>

namespace
{
	// メニューと同じインク色。紙の縁・木の机は少し暖かい色にする。
	constexpr XMFLOAT4 INK{ 0.13f, 0.065f, 0.23f, 1 };
	constexpr XMFLOAT4 GRAPE{ 0.36f, 0.17f, 0.82f, 1 };
	constexpr XMFLOAT4 PINK{ 1, 0.21f, 0.53f, 1 };
	constexpr XMFLOAT4 CYAN{ 0.20f, 0.86f, 0.98f, 1 };
	constexpr XMFLOAT4 LIME{ 0.78f, 0.96f, 0.20f, 1 };
	constexpr XMFLOAT4 GOLD{ 1, 0.75f, 0.10f, 1 };
	constexpr XMFLOAT4 PAPER{ 1, 0.963f, 0.853f, 1 };
	constexpr XMFLOAT4 WHITE{ 1, 1, 1, 1 };
	constexpr XMFLOAT4 SHADOW{ 0.10f, 0.025f, 0.17f, 0.34f };
	constexpr XMFLOAT4 COLORS[] = { CYAN, GOLD, PINK, LIME, GRAPE };
	constexpr float LOOP = 2.35f;

	float Unit(float v) { return (std::min)(1.0f, (std::max)(0.0f, v)); }

	void Box(float x, float y, float w, float h, const XMFLOAT4& color, float angle = 0)
	{
		auto quad = QuadCalcRect({ x, y, w, h });
		if (angle != 0) quad = QuadCalcRotate(quad, x + w * 0.5f, y + h * 0.5f, angle);
		Number2DDrawQuad(quad, color);
	}

	void Label(const char* label, float x, float y, float height, float maxWidth,
		const XMFLOAT4& color, TEXT2D_FONT font = TEXT2D_FONT_BOLD, float angle = 0)
	{
		const int id = Text2DCreate(label, font);
		const float aspect = Text2DGetAspect(id);
		if (aspect <= 0) return;
		height = (std::min)(height, maxWidth / aspect);
		const float width = aspect * height;
		auto quad = QuadCalcRect({ x - width * 0.5f, y - height * 0.5f, width, height });
		if (angle != 0) quad = QuadCalcRotate(quad, x, y, angle);
		Text2DDrawQuad(id, quad, color);
	}

	// 角度順の三角形を同じ色でまとめて描く。星・歯車・楕円の影に共用。
	void Burst(float x, float y, float width, float height, int points, float inset, const XMFLOAT4& color, float rotation = 0)
	{
		QUAD2D fan[48];
		float px = x, py = y;
		for (int i = 0; i <= points * 2; ++i) {
			const float a = rotation + i * XM_PI / points;
			const float r = i % 2 == 0 ? 1.0f : inset;
			const float dx = x + sinf(a) * r * width;
			const float dy = y - cosf(a) * r * height;
			if (i > 0) fan[i - 1] = { { x, px, dx, dx }, { y, py, dy, dy } };
			px = dx;
			py = dy;
		}
		Number2DDrawQuads(fan, points * 2, color);
	}

	void Star(float x, float y, float size, float angle, const XMFLOAT4& color)
	{
		Burst(x + 2, y + 4, size + 3, size + 3, 5, 0.54f, SHADOW, angle);
		Burst(x, y, size + 3, size + 3, 5, 0.54f, WHITE, angle);
		Burst(x, y, size, size, 5, 0.5f, color, angle);
	}

	void Tape(float x, float y, float angle, const XMFLOAT4& color)
	{
		Box(x - 52, y - 12, 104, 24, color, angle);
		QUAD2D stripes[8];
		for (int i = 0; i < 8; ++i)
			stripes[i] = QuadCalcRotate(QuadCalcSkew({ x - 46 + i * 12, y - 12, 6, 24 }, 6), x, y, angle);
		Number2DDrawQuads(stripes, 8, { 1, 1, 1, 0.38f });
	}

	void Ring(float x, float y)
	{
		Box(x - 18, y - 6, 38, 17, SHADOW);
		for (int side : { -1, 1 }) Burst(x + side * 18, y, 8, 9, 9, 1, INK);
		Box(x - 20, y - 6, 40, 12, INK);
		Box(x - 18, y - 4, 36, 8, { 0.55f, 0.5f, 0.70f, 1 });
		Box(x - 17, y - 3, 34, 3, WHITE);
	}

	void Confetti(float x, float y, float t, float radius)
	{
		if (t <= 0 || t >= 1) return;
		for (int k = 0; k < 5; ++k) {
			QUAD2D bits[6];
			for (int i = 0; i < 6; ++i) {
				const int n = 5 * i + k;
				const float a = n * 2.4f;
				const float d = radius * (0.65f + 0.10f * (n % 5)) * (1 - (1 - t) * (1 - t));
				const float px = x + cosf(a) * d;
				const float py = y + sinf(a) * d * 0.68f + radius * (1.35f * t * t - 0.72f * t);
				const float w = 3 + 8 * fabsf(cosf(a + 11 * t));
				bits[i] = QuadCalcRotate(QuadCalcRect({ px, py, w, 6 }), px, py, a + 8 * t);
			}
			auto color = COLORS[k];
			color.w = Unit((1 - t) * 4);
			Number2DDrawQuads(bits, 6, color);
		}
	}

	void DrawBinding(int wood)
	{
		Box(0, 0, 1280, 720, { 0.78f, 0.43f, 0.22f, 1 });
		Text2DDrawQuad(wood, QuadCalcRect({ 0, 0, 1280, 720 }), WHITE);
		// 机の両端の色鉛筆。六角軸の明るい面と暗い面を分ける。
		for (int i = 0; i < 5; ++i) {
			const float x = i < 3 ? 30 + i * 33.0f : 1220 + (i - 3) * 40.0f;
			const float y = i < 3 ? 55 + i * 62.0f : 426 - (i - 3) * 78.0f;
			const float angle = i < 3 ? 0.37f : -0.27f;
			const auto strip = [&](float dx, float dy, float w, float h, const XMFLOAT4& color) {
				Number2DDrawQuad(QuadCalcRotate(QuadCalcRect({ x + dx, y + dy, w, h }), x, y, angle), color);
			};
			strip(-10, 5, 30, 310, SHADOW);
			strip(-14, 0, 28, 305, COLORS[i]);
			strip(-11, 0, 5, 305, { 1, 1, 1, 0.4f });
			strip(7, 0, 7, 305, { 0.12f, 0.04f, 0.2f, 0.22f });
			Number2DDrawQuad(QuadCalcRotate({ { x, x + 14, x - 14, x + 14 }, { y - 40, y, y, y } }, x, y, angle),
				{ 1, 0.84f, 0.59f, 1 });
			strip(-3, -42, 6, 10, COLORS[i]);
		}
		Box(93, 55, 1120, 644, SHADOW, 0.008f);
		Box(82, 38, 1116, 640, INK);
		Box(87, 43, 1106, 630, GRAPE);
		for (int i = 0; i < 4; ++i) {
			Box(1152, 101 + i * 92.0f, 65, 68, INK, 0.05f);
			Box(1152, 103 + i * 92.0f, 62, 60, COLORS[i], 0.05f);
		}
		for (int i = 3; i >= 0; --i) {
			Box(111 - 3.0f * i, 57 + 5.0f * i, 1058 + 6.0f * i, 588, { 0.63f, 0.41f, 0.29f, 1 });
			Box(111 - 3.0f * i, 57 + 5.0f * i, 1058 + 6.0f * i, 586, PAPER);
		}
		RECT2D rules[22];
		for (int i = 0; i < 22; ++i) rules[i] = { 662, 88 + 25.0f * i, 492, 1 };
		Number2DDrawRects(rules, 22, { 0.32f, 0.61f, 0.85f, 0.26f });
		Box(691, 58, 2, 584, { 1, 0.27f, 0.46f, 0.3f });
		for (int i = 0; i < 8; ++i) {
			const float w = 30 - i * 4.0f;
			Box(640 - w, 57, w * 2, 586, { 0.23f, 0.10f, 0.23f, 0.049f });
		}
		for (int i = 0; i < 9; ++i) Ring(640, 102 + 62.0f * i);
	}

	// 3D の試合を描いた後の小窓。手前にある地形で見本の体が欠けないよう深度だけ消す。
	void ClearExampleDepth()
	{
		auto* context = DirectXGetDeviceContext();
		Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth;
		context->OMGetRenderTargets(0, nullptr, depth.GetAddressOf());
		if (depth) context->ClearDepthStencilView(depth.Get(), D3D11_CLEAR_DEPTH, 1, 0);
	}
}

void TutorialBook::Reset(const SkinnedModel& model, bool keyboard, bool calm)
{
	m_Model = &model;
	m_Model->Reset(m_Pose);
	m_Keyboard = keyboard;
	m_Calm = calm;
	m_Read = m_Turn = m_Finish = m_Age = 0;
	m_Sticker = nullptr;
	m_StickerAge = 0;
	m_Practice = {};
	m_Count = 0;
	m_Desk = Text2DLoadImage("assets/textures/toyroom/wood.png");
	for (int i = 0; i < ARM_TYPE_NONE; ++i) {
		m_Collected[i] = false;
		m_Icons[i] = Text2DLoadImage(ArmGetIconFile(static_cast<ARM_TYPE>(i)));
	}
}

void TutorialBook::Finalize()
{
	m_Page.Finalize();
	m_Model = nullptr;
	m_Pose = {};
}

void TutorialBook::UpdateOpening(float dt, bool skip)
{
	if (m_Read < READ_SECONDS) {
		m_Read += dt;
		if (skip) m_Read = READ_SECONDS;
		if (m_Read >= READ_SECONDS) SePlay(SE_MENU_PAGE, 0.76f);
		Animate(dt);
	}
	else {
		m_Turn = m_Calm ? TURN_SECONDS : m_Turn + dt;
		if (!IsOpening()) m_Page.Finalize();
	}
}

void TutorialBook::Collect(ARM_TYPE arm)
{
	if (m_Collected[arm]) return;
	m_Collected[arm] = true;
	++m_Count;
	SePlay(SE_GUIDE_BOOK, 0.58f);
}

void TutorialBook::Update(float dt, float elapsed, const TUTORIAL_ACTIONS& actions)
{
	const auto before = m_Practice.GetDone();
	const auto step = m_Practice.GetStep();
	m_Practice.Step(elapsed, actions);
	m_Age = elapsed - m_Practice.GetStart();
	m_StickerAge += dt;
	const auto& done = m_Practice.GetDone();
	const char* message = nullptr;
	if (done.Jumped && !before.Jumped) message = "２段ジャンプ！";
	else if (done.Dashed && !before.Dashed) message = "ダッシュ成功！";
	else if (done.Held && !before.Held) message = "長押し成功！";
	else if (done.Tapped && !before.Tapped) message = "単押し成功！";
	else if (done.Hit && !before.Hit) message = "命中！";
	else if (done.Moved && done.Looked && !(before.Moved && before.Looked)) message = "移動と視点 バッチリ！";
	if (message) {
		m_Sticker = message;
		m_StickerAge = 0;
		SePlay(SE_MENU_PASTE, 0.65f);
	}
	else if (m_Practice.GetStep() != step) SePlay(SE_MENU_PAGE, 0.44f);
	Animate(dt);
}

bool TutorialBook::UpdateFinish(float dt)
{
	if (m_Finish == 0) SePlay(SE_MENU_PAGE, 0.7f);
	const float before = m_Finish;
	m_Finish += dt;
	if (before < TURN_SECONDS && m_Finish >= TURN_SECONDS) SePlay(SE_MENU_LOAD_BELL, 0.7f);
	Animate(dt);
	return m_Finish >= FINISH_SECONDS;
}

void TutorialBook::Animate(float dt)
{
	SKINNED_REQUEST request{};
	const float phase = fmodf(m_Age, LOOP);
	if (IsSpread()) {
		request.Clip = m_Finish > 0 ? SKINNED_CLIP::Idle : SKINNED_CLIP::Run;
		request.Speed = 0.76f;
	}
	else if (m_Practice.GetStep() == TutorialStep::Move) request.Clip = SKINNED_CLIP::Run;
	else if (m_Practice.GetStep() == TutorialStep::Jump) {
		if (phase < 1.43f) {
			request.Clip = phase < 0.88f ? SKINNED_CLIP::Jump : SKINNED_CLIP::Fall;
			request.ClipTime = phase < 0.48f ? phase : phase < 0.88f ? phase - 0.48f : phase - 0.88f;
		}
		else if (phase < 1.68f) request.Clip = SKINNED_CLIP::Land;
		else if (!m_Calm) request.Clip = SKINNED_CLIP::Run;
	}
	else if (m_Practice.GetStep() == TutorialStep::Dash) {
		if (phase >= 0.50f && phase < 0.96f) request.Clip = SKINNED_CLIP::Dash;
		else if (phase >= 1.68f && !m_Calm) request.Clip = SKINNED_CLIP::Run;
	}
	else return;
	m_Model->Update(m_Pose, request, dt, 0.08f);
}

void TutorialBook::CaptureFinish() const
{
	if (!m_Calm) m_Page.Capture();
}

void TutorialBook::DrawTurn() const
{
	if (!m_Calm && m_Turn < TURN_SECONDS) m_Page.Draw(m_Turn / TURN_SECONDS);
}

void TutorialBook::DrawSpread() const
{
	const bool finish = m_Finish > 0;
	const float t = finish ? m_Finish : m_Read;
	DrawBinding(m_Desk);

	// 左のページは、飛び出すミオと紙を重ねた放射線。
	Box(137, 88, 459, 519, SHADOW, -0.025f);
	Box(132, 82, 459, 519, GRAPE, -0.025f);
	Burst(366, 344, 218, 200, 18, 0.63f, { 0.50f, 0.31f, 0.95f, 1 }, 0.10f);
	Burst(366, 343, 189, 169, 12, 0.78f, PINK, -0.1f);
	Burst(366, 343, 166, 156, 15, 0.84f, GOLD, 0.12f);
	Tape(194, 88, -0.28f, CYAN);
	Tape(540, 596, -0.25f, PINK);
	const float lift = m_Calm ? 0 : 6 * sinf(t * 4.2f);
	Burst(368, 506, 103, 17, 20, 1, SHADOW);
	CodexMenu::DrawModelPreview(*m_Model, m_Pose, CHARACTER_DEFAULT,
		{ 163, 138 + lift, 400, 409 }, -0.45f + lift * 0.018f, 2.42f, 0);
	Star(206, 245, 24, -0.28f, GOLD);
	Star(527, 392, 32, 0.19f, CYAN);
	Star(213, 452, 17, 0.27f, LIME);
	Box(198, 108, 330, 51, INK, -0.054f);
	Label("ブラキオンファイト", 363, 133, 34, 309, LIME, TEXT2D_FONT_POP, -0.054f);
	Box(166, 522, 410, 65, INK, -0.053f);
	Box(159, 514, 410, 65, WHITE, -0.053f);
	Label(finish ? "おつかれさま！" : "あそびかたブック", 364, 545, 48, 390, INK, TEXT2D_FONT_POP, -0.053f);

	const float cx = 916;
	Box(720, 99, 399, 65, INK, -0.035f);
	Box(715, 94, 399, 65, finish ? LIME : GOLD, -0.035f);
	Label(finish ? "練習のきろく" : "ミオと１分チャレンジ", cx, 126, 41, 372, INK, TEXT2D_FONT_POP, -0.035f);
	if (!finish) {
		const char* const actions[] = { "移動と視点", "ダブルジャンプ", "ダッシュ", "左腕・右腕" };
		const char* const keys[] = {
			m_Keyboard ? "WASD と マウス／矢印" : "左・右スティック",
			m_Keyboard ? "Space → 空中で Space" : "× → 空中で ×",
			m_Keyboard ? "Ｃ キー" : "○ ボタン",
			m_Keyboard ? "Ｊ・Ｋ ／ 左右クリック" : "L1 ・ R1"
		};
		for (int i = 0; i < 4; ++i) {
			const float y = 222 + 69.0f * i;
			const float offset = m_Calm ? 0 : 23 * (1 - Unit((t - 0.09f * i) * 5));
			Box(709 + offset, y - 22, 152, 44, COLORS[i], -0.04f);
			Label(actions[i], 785 + offset, y, 26, 146, INK, TEXT2D_FONT_POP, -0.04f);
			Label(keys[i], 1002, y, 27, 245, INK);
		}
		Label("腕はサッと押すか、長押しして離そう！", cx, 505, 26, 434, GRAPE, TEXT2D_FONT_POP);
		Label(m_Keyboard ? "Enter ですぐに始める" : "○ ですぐに始める", cx, 579, 24, 380, INK);
		Box(754, 607, 324, 6, { 0.86f, 0.75f, 0.68f, 1 });
		Box(754, 607, 324 * Unit(m_Read / READ_SECONDS), 6, PINK);
		if (m_Read >= READ_SECONDS && !m_Calm) m_Page.Capture();
		return;
	}

	const auto& done = m_Practice.GetDone();
	const char* const names[] = { "移動と視点", "２段ジャンプ", "ダッシュ", "単押し", "長押し", "ダミーに命中" };
	const bool earned[] = { done.Moved && done.Looked, done.Jumped, done.Dashed, done.Tapped, done.Held, done.Hit };
	for (int i = 0; i < 6; ++i) {
		const float x = 740 + 212.0f * (i % 2), y = 224 + 62.0f * (i / 2);
		const float scale = m_Calm ? 1 : Unit((t - 0.42f - 0.07f * i) * 7);
		if (earned[i] && scale > 0) Star(x, y, 21 * scale, -0.2f, GOLD);
		else Burst(x, y, 15, 15, 5, 0.52f, { 0.81f, 0.73f, 0.7f, 1 });
		Label(names[i], x + 101, y, 26, 145, INK);
	}
	Label("集めたアーム", cx, 414, 31, 353, GRAPE, TEXT2D_FONT_POP);
	for (int i = 0; i < ARM_TYPE_NONE; ++i) {
		const float x = 732.0f + 46 * i;
		Burst(x, 473, 21, 21, 12, 1, m_Collected[i] ? INK : XMFLOAT4{ 0.88f, 0.82f, 0.75f, 1 });
		Text2DDraw(m_Icons[i], x, 459, 28, GLYPH_ALIGN_CENTER, m_Collected[i] ? ARM_THEME_COLORS[i] : PAPER);
	}
	Label(m_Count == ARM_TYPE_NONE ? "全種類そろった！" : "もう一度、別の腕でも遊んでみよう！", cx, 563, 29, 425, INK, TEXT2D_FONT_POP);
	if (!m_Calm) {
		Confetti(367, 306, (t - 0.44f) * 0.66f, 341);
		m_Page.Draw(t / TURN_SECONDS);
	}
}

void TutorialBook::DrawExample(float x, float y) const
{
	const float phase = fmodf(m_Age, LOOP);
	const auto step = m_Practice.GetStep();
	float dx = 0, rise = 0;
	float yaw = -1.35f;
	if (step == TutorialStep::Jump) {
		// 2回目の踏み切りで上向きの速度が戻る。上昇・落下の境で姿勢を替える。
		const float air = phase < 0.48f ? phase : phase - 0.48f;
		const float initial = phase < 0.48f ? 0 : 33.0f;
		rise = fmaxf(0, initial + 176 * air - 223 * air * air);
		dx = 112 * Unit(phase / 1.04f);
		for (int i = 0; i < 2; ++i) {
			const float cx = x + 21 + 53 * i, cy = y + 132 - 33 * i;
			Burst(cx, cy, 15, 15, 12, 1, phase >= i * 0.48f ? GOLD : PAPER);
			Label(i == 0 ? "1" : "2", cx, cy, 21, 20, INK, TEXT2D_FONT_POP);
		}
	}
	else if (step == TutorialStep::Dash) {
		dx = 155 * Unit((phase - 0.5f) / 0.34f);
		if (phase >= 0.5f && phase < 0.98f && !m_Calm) {
			for (int j = 0; j < 4; ++j) Box(x + 12 + dx * 0.57f, y + 91 + 12.0f * j, 35 + dx * 0.29f, 4, LIME);
		}
	}
	else {
		dx = 71 - cosf(phase * XM_2PI / LOOP) * 71;
		yaw = -1.37f * sinf(phase * XM_2PI / LOOP);
	}
	// 見本の最初の位置へは、振り返って走って戻る。
	if (m_Calm) dx = 74;
	else if (step != TutorialStep::Move && phase > 1.53f) {
		dx *= 1 - Unit((phase - 1.68f) / 0.57f);
		yaw += 2.7f * (Unit((phase - 1.53f) / 0.19f) - Unit((phase - 2.2f) / 0.15f));
	}
	Box(x + 14, y + 160, 258, 4, WHITE);
	Burst(x + 67 + dx, y + 157, 35 - rise * 0.19f, 6, 14, 1, SHADOW);
	ClearExampleDepth();
	CodexMenu::DrawModelPreview(*m_Model, m_Pose, CHARACTER_DEFAULT, { x + dx + 4, y + 45 - rise, 125, 125 }, yaw, 2.55f, 0);
}

void TutorialBook::DrawGuide(const ArmManager& arms) const
{
	const auto step = m_Practice.GetStep();
	const int index = static_cast<int>(step);
	const auto& done = m_Practice.GetDone();
	const bool bare = arms.GetType(0) == ARM_TYPE_NONE && arms.GetType(1) == ARM_TYPE_NONE;
	const char* const titles[] = { "移動と視点", "ダブルジャンプ", "ダッシュ", "腕を使ってみよう", "自由にためそう！" };
	const char* key = nullptr;
	const char* hint = nullptr;
	switch (step) {
	case TutorialStep::Move:
		key = m_Keyboard ? "W A S D  で移動" : "左スティックで移動";
		hint = m_Keyboard ? "マウス・矢印キーで見回そう" : "右スティックで見回そう";
		break;
	case TutorialStep::Jump:
		key = m_Keyboard ? "Space でジャンプ" : "× でジャンプ";
		hint = m_Keyboard ? "空中でもう一度 Space！" : "空中でもう一度 ×！";
		break;
	case TutorialStep::Dash:
		key = m_Keyboard ? "進みたい方向 ＋ C" : "左スティック ＋ ○";
		hint = "空中でも使えるよ！";
		break;
	case TutorialStep::Attack:
		key = m_Keyboard ? "左腕 Ｊ　右腕 Ｋ" : "左腕 L1　右腕 R1";
		hint = !done.Tapped ? "短く押してダミーに攻撃！" : !done.Held ? "次は長押しして離そう！" : "ダミーをふっ飛ばそう！";
		break;
	case TutorialStep::Free:
		key = m_Keyboard ? "Ｊ・Ｋ ／ 左右クリック" : "左腕 L1　右腕 R1";
		hint = !done.Tapped ? "短く押してダミーに攻撃！" : !done.Held ? "長押しして離してみよう！" : "両手が埋まると右腕を交換";
		break;
	}
	const bool example = step == TutorialStep::Move || step == TutorialStep::Jump || step == TutorialStep::Dash;
	if (!example && bare) {
		key = "カプセルに触れよう";
		hint = "腕を拾ってダミーに攻撃！";
	}
	const float x = 28, y = 42 + (m_Calm ? 0 : 20 * (1 - Unit(m_Age * 5)));
	const float height = example ? 332.0f : 197.0f;
	Box(x + 6, y + 8, 320, height, SHADOW);
	Box(x - 3, y - 3, 326, height + 6, INK);
	Box(x, y, 320, height, PAPER);
	Box(x + 14, y, 2, height, { 1, 0.65f, 0.7f, 1 });
	Box(x + 25, y + 13, 276, 46, index == 4 ? LIME : COLORS[index], -0.02f);
	Label(titles[index], x + 164, y + 35, 34, 266, INK, TEXT2D_FONT_POP, -0.02f);
	Tape(x + 241, y - 6, 0.09f, GOLD);
	Label(key, x + 165, y + 86, 28, 286, GRAPE, TEXT2D_FONT_POP);
	Label(hint, x + 165, y + 120, 25, 290, INK);
	if (example) {
		Box(x + 23, y + 145, 283, 174, GRAPE);
		DrawExample(x + 23, y + 145);
	}
	else {
		for (int i = 0; i < ARM_TYPE_NONE; ++i) {
			const float cx = x + 40 + 31.0f * i;
			Burst(cx, y + 164, 14, 14, 9, 1, m_Collected[i] ? INK : XMFLOAT4{ 0.84f, 0.8f, 0.75f, 1 });
			Text2DDraw(m_Icons[i], cx, y + 154, 20, GLYPH_ALIGN_CENTER, m_Collected[i] ? ARM_THEME_COLORS[i] : WHITE);
		}
	}
	if (m_Sticker != nullptr && m_StickerAge < 1.36f) {
		const float cy = y + height + 36;
		const float pop = m_Calm ? 1 : 1 + 0.22f * (1 - Unit(m_StickerAge * 6));
		Box(x + 165 - 127 * pop, cy - 21 * pop + 4, 254 * pop, 42 * pop, INK, -0.07f);
		Box(x + 160 - 127 * pop, cy - 21 * pop, 254 * pop, 42 * pop, LIME, -0.07f);
		Label(m_Sticker, x + 160, cy, 28 * pop, 233 * pop, INK, TEXT2D_FONT_POP, -0.07f);
		Star(x + 32, cy + 7, 21, 0.1f, GOLD);
		if (!m_Calm) Confetti(x + 160, cy, m_StickerAge * 1.36f, 151);
	}
}

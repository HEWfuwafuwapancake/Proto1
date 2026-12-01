#include "game/hitboxview.h"
#include "game/fightermanager.h"
#include "core/gametime.h"
#include "physics/areacalc.h"
#include "render/shape.h"
#include <math.h>

namespace
{
	// ---- 調整用の値 ----
	static constexpr float KEEP_SECONDS = 0.15f; // 記録した攻撃の形を残す秒数（速い振りの通り道も見えるように）
	static constexpr XMFLOAT4 ATTACK_COLOR = { 0.85f, 0.05f, 0.05f, 0.45f }; // 攻撃の当たり判定の色
	// HITBOX_COLOR の順：ふつうの攻撃・地砕き突進・巨大拳・異空間の輪（濃さは ATTACK_COLOR.w を使う）。
	static constexpr XMFLOAT3 TINTS[] = { { 0.85f, 0.05f, 0.05f }, { 1.0f, 0.55f, 0.05f }, { 0.75f, 0.15f, 0.95f }, { 0.2f, 0.85f, 1.0f } };
	static_assert(sizeof(TINTS) / sizeof(TINTS[0]) == HITBOX_COLOR_COUNT, "色の種類ごとに色を決める");
	static constexpr XMFLOAT4 BODY_COLOR = { 1.0f, 1.0f, 1.0f, 0.30f }; // 体の当たり判定の色
	static constexpr XMFLOAT4 BODY_HELD_COLOR = { 1.0f, 0.85f, 0.2f, 0.35f }; // つかまれている体の色
	static constexpr int SECTOR_RIBS = 12; // 扇を描く板の数
	static constexpr float SECTOR_FILL_RATE = 0.2f; // 扇の面の濃さ（攻撃の色の濃さに掛ける。板が重なるので薄く）
	static constexpr float SECTOR_LINE_RATE = 1.8f; // 扇のふちの線の濃さ（攻撃の色の濃さに掛ける）
	static constexpr float SECTOR_LINE_RADIUS = 0.03f; // 扇のふちの線の太さ（半径）

	XMFLOAT3 ToFloat3(const VEC3& v) { return { v.X, v.Y, v.Z }; }

	// 線分の両端に球を付けてカプセルを描く（縦向き以外も描けるように、円柱と球で組む）。
	void DrawCapsuleShape(const CAPSULE& capsule, const XMFLOAT4& color)
	{
		ShapeDrawSphere(ToFloat3(capsule.Start), capsule.Radius, color);
		ShapeDrawCylinder(ToFloat3(capsule.Start), ToFloat3(capsule.End), capsule.Radius, color);
		ShapeDrawSphere(ToFloat3(capsule.End), capsule.Radius, color);
	}
}

void HitboxView::Initialize()
{
	m_Visible = false;
	Reset();
}

void HitboxView::Reset()
{
	m_Count = 0;
}

void HitboxView::Update()
{
	const float dt = GameTimeGetDeltaTime();
	int kept = 0;
	for (int i = 0; i < m_Count; ++i) {
		m_Hitboxes[i].Seconds -= dt;
		if (m_Hitboxes[i].Seconds > 0.0f) m_Hitboxes[kept++] = m_Hitboxes[i];
	}
	m_Count = kept;
}

void HitboxView::SetVisible(bool visible)
{
	m_Visible = visible;
	if (!visible) Reset();
}

void HitboxView::Add(const HITBOX& hitbox)
{
	if (!m_Visible) return;
	// いっぱいなら、いちばん古い形を捨てて新しい形を入れる。
	if (m_Count >= MAX_HITBOXES) {
		for (int i = 1; i < m_Count; ++i) m_Hitboxes[i - 1] = m_Hitboxes[i];
		--m_Count;
	}
	m_Hitboxes[m_Count] = hitbox;
	m_Hitboxes[m_Count].Seconds = KEEP_SECONDS;
	++m_Count;
}

void HitboxView::AddSphere(const SPHERE& sphere, HITBOX_COLOR color)
{
	Add({ HITBOX_SPHERE, sphere.Center, {}, sphere.Radius, 0.0f, 0.0f, 0.0f, 0.0f, color });
}

void HitboxView::AddCapsule(const CAPSULE& capsule, HITBOX_COLOR color)
{
	Add({ HITBOX_CAPSULE, capsule.Start, capsule.End, capsule.Radius, 0.0f, 0.0f, 0.0f, 0.0f, color });
}

void HitboxView::AddBox(const VEC3& start, const VEC3& end, float width, float height, HITBOX_COLOR color)
{
	Add({ HITBOX_BOX, start, end, 0.0f, 0.0f, width, height, 0.0f, color });
}

void HitboxView::AddSector(const VEC3& origin, const VEC3& forward, float minRadius, float radius, float halfAngle, float halfHeight)
{
	Add({ HITBOX_SECTOR, origin, forward, radius, minRadius, halfAngle, halfHeight, 0.0f });
}

void HitboxView::DrawSector(const HITBOX& hitbox, float alpha) const
{
	// 正面の上下の傾きを求め、水平の扇を同じだけ傾けて、細い板を並べて描く。
	const VEC3 forward = hitbox.End;
	const float flatLength = sqrtf(forward.X * forward.X + forward.Z * forward.Z);
	if (flatLength <= 0.0f) return;
	const VEC3 flat{ forward.X / flatLength, 0.0f, forward.Z / flatLength };
	const float pitch = atan2f(forward.Y, flatLength);
	const float step = hitbox.HalfAngle * 2.0f / SECTOR_RIBS;
	const float width = 2.0f * hitbox.Radius * sinf(fminf(step, XM_PI) * 0.5f);
	// 板は重なって濃くなるので面はごく薄くし、形はふちの線で見せる。
	const XMFLOAT4 fill{ ATTACK_COLOR.x, ATTACK_COLOR.y, ATTACK_COLOR.z, alpha * SECTOR_FILL_RATE };
	const XMFLOAT4 line{ ATTACK_COLOR.x, ATTACK_COLOR.y, ATTACK_COLOR.z, fminf(1.0f, alpha * SECTOR_LINE_RATE) };
	// 扇の面に垂直な向き（傾けた扇の「上」）。
	const VEC3 up{ -flat.X * sinf(pitch), cosf(pitch), -flat.Z * sinf(pitch) };
	const VEC3 top = Vec3Scale(up, hitbox.HalfHeight), bottom = Vec3Scale(up, -hitbox.HalfHeight);
	VEC3 previousOuter{};
	for (int i = 0; i <= SECTOR_RIBS; ++i) {
		const VEC3 around = AreaCalcRotateYaw(flat, -hitbox.HalfAngle + step * i);
		const VEC3 rib{ around.X * cosf(pitch), sinf(pitch), around.Z * cosf(pitch) };
		const VEC3 inner = Vec3Add(hitbox.Start, Vec3Scale(rib, hitbox.MinRadius));
		const VEC3 outer = Vec3Add(hitbox.Start, Vec3Scale(rib, hitbox.Radius));
		// 外側の弧（上下）と、両端の辺・外側の縦の線。
		if (i > 0) {
			for (const VEC3& h : { top, bottom }) {
				ShapeDrawCylinder(ToFloat3(Vec3Add(previousOuter, h)), ToFloat3(Vec3Add(outer, h)), SECTOR_LINE_RADIUS, line);
			}
		}
		if (i == 0 || i == SECTOR_RIBS) {
			for (const VEC3& h : { top, bottom }) {
				ShapeDrawCylinder(ToFloat3(Vec3Add(inner, h)), ToFloat3(Vec3Add(outer, h)), SECTOR_LINE_RADIUS, line);
			}
			ShapeDrawCylinder(ToFloat3(Vec3Add(outer, bottom)), ToFloat3(Vec3Add(outer, top)), SECTOR_LINE_RADIUS, line);
		}
		// 面：隣の線との間に細い板を置く（板の幅は外側の弦の長さ）。
		if (i < SECTOR_RIBS) {
			const VEC3 middle = AreaCalcRotateYaw(flat, -hitbox.HalfAngle + step * (i + 0.5f));
			const VEC3 ribMiddle{ middle.X * cosf(pitch), sinf(pitch), middle.Z * cosf(pitch) };
			ShapeDrawBoxAlong(ToFloat3(Vec3Add(hitbox.Start, Vec3Scale(ribMiddle, hitbox.MinRadius))),
				ToFloat3(Vec3Add(hitbox.Start, Vec3Scale(ribMiddle, hitbox.Radius))), width, hitbox.HalfHeight * 2.0f, fill);
		}
		previousOuter = outer;
	}
}

void HitboxView::Draw(const FighterManager& fighters) const
{
	if (!m_Visible) return;
	for (int i = 0; i < FIGHTER_COUNT; ++i) {
		const Fighter& fighter = fighters.GetFighter(i);
		if (!fighter.IsActive()) continue;
		DrawCapsuleShape(fighter.GetBody(), fighter.IsHeld() ? BODY_HELD_COLOR : BODY_COLOR);
	}
	for (int i = 0; i < m_Count; ++i) {
		const HITBOX& hitbox = m_Hitboxes[i];
		// 消える前の少しの間だけ、だんだん薄くする。
		const float alpha = ATTACK_COLOR.w * fminf(1.0f, hitbox.Seconds / KEEP_SECONDS * 2.0f);
		const XMFLOAT3& tint = TINTS[hitbox.Color];
		const XMFLOAT4 color{ tint.x, tint.y, tint.z, alpha };
		switch (hitbox.Kind) {
		case HITBOX_SPHERE: ShapeDrawSphere(ToFloat3(hitbox.Start), hitbox.Radius, color); break;
		case HITBOX_CAPSULE: DrawCapsuleShape({ hitbox.Start, hitbox.End, hitbox.Radius }, color); break;
		case HITBOX_SECTOR: DrawSector(hitbox, alpha); break;
		case HITBOX_BOX: ShapeDrawBoxAlong(ToFloat3(hitbox.Start), ToFloat3(hitbox.End), hitbox.HalfAngle, hitbox.HalfHeight, color); break;
		}
	}
}

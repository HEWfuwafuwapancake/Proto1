#include "physics/capsuleguidecalc.h"
#include "core/mathutil.h"
#include <algorithm>
#include <math.h>

// 調整用の値（長さはワールドの m）
static constexpr float DEGREE = 3.14159265f / 180.0f;
static constexpr float MAX_DISTANCE = 20.0f;		// これより遠いカプセルは指さない（近くに1つもなければ、いちばん近い1つだけ指す）
static constexpr float KEEP_BONUS = 1.0f;			// 今指しているカプセルを、これだけ近いとみなす（順位が細かく入れ替わらないように）
static constexpr float OVERLAP_ANGLE = 35.0f * DEGREE;	// 近い方の矢印と向きがこれより近ければ、重なるので指さない
static constexpr float OVERLAP_KEEP_ANGLE = 30.0f * DEGREE;	// 今指しているカプセルは、ここまで近づいても残す
static constexpr float FADE_SECONDS = 0.15f;		// 矢印が出る・消えるのにかかる秒数
static constexpr float FULL_DISTANCE = 3.0f;		// これより近ければ、いちばん太く長い
static constexpr float LENGTH_NEAR = 2.0f;			// 近いときの、足元から矢印の先までの長さ
static constexpr float LENGTH_FAR = 1.0f;			// 遠いときの長さ
static constexpr float LENGTH_TO_CAMERA = 1.0f;		// 矢印の先を、足元からカメラの側へ出してよい距離（これより出ると画面の下へはみ出す）
static constexpr float FRONT_HIDE_ANGLE = 25.0f * DEGREE;	// カメラから見て自分の真後ろ：この角度までは体に隠れるので消す
static constexpr float FRONT_SHOW_ANGLE = 40.0f * DEGREE;	// この角度から、ふつうの濃さで出す
static constexpr float NEAR_START = 3.0f;			// カプセルが水平にこれより近づいたら、全部の矢印を薄め始める
static constexpr float NEAR_END = 1.5f;				// ここまで近づいたら全部消す
static constexpr float NEAR_HEIGHT = 1.5f;			// 高さの差がこれより大きいカプセルでは薄めない（高台の真下など）
static constexpr float LIT_SECONDS = 0.15f;			// 区画を1つ光らせておく秒数
static constexpr float MIN_HORIZONTAL = 0.01f;		// 水平の距離がこれより短いときは、向きが決まらない

void CapsuleGuideCalc::Reset()
{
	for (auto& slot : m_Slots) slot = {};
	m_NearFade = 1.0f;
	m_Count = 0;
}

int CapsuleGuideCalc::CalcLitSegment(float seconds)
{
	const int step = static_cast<int>(seconds / LIT_SECONDS) % (SEGMENTS + 1);
	return step < SEGMENTS ? step : -1;
}

void CapsuleGuideCalc::Select(const VEC3& feet, const std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY>& items)
{
	float angles[ArmCapsuleCalc::CAPACITY] = {};
	float scores[ArmCapsuleCalc::CAPACITY] = {};
	bool waiting[ArmCapsuleCalc::CAPACITY] = {};
	bool wasSelected[ArmCapsuleCalc::CAPACITY] = {};
	int closest = -1;
	float closestDistance = 0.0f;
	for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
		wasSelected[i] = m_Slots[i].Selected;
		m_Slots[i].Selected = false;
		const VEC3 to = Vec3Sub(items[i].Position, feet);
		if (!items[i].Active || hypotf(to.X, to.Z) < MIN_HORIZONTAL) continue;
		const float distance = Vec3Length(to);
		if (closest < 0 || distance < closestDistance) {
			closest = i;
			closestDistance = distance;
		}
		// 1m の優遇は範囲内の順位だけに使う。
		if (distance > MAX_DISTANCE) continue;
		waiting[i] = true;
		angles[i] = atan2f(to.X, to.Z);
		scores[i] = distance - (wasSelected[i] ? KEEP_BONUS : 0.0f);
	}
	if (closest >= 0 && closestDistance > MAX_DISTANCE) {
		m_Slots[closest].Selected = true;
		return;
	}
	int chosen[MAX_TARGETS];
	int count = 0;
	while (count < MAX_TARGETS) {
		int nearest = -1;
		for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
			if (waiting[i] && (nearest < 0 || scores[i] < scores[nearest])) nearest = i;
		}
		if (nearest < 0) break;
		waiting[nearest] = false;
		// 近い方の矢印と重なるものは飛ばし、次に近いものを調べる。
		const float overlap = wasSelected[nearest] ? OVERLAP_KEEP_ANGLE : OVERLAP_ANGLE;
		bool overlapped = false;
		for (int k = 0; k < count; ++k) {
			if (fabsf(WrapYaw(angles[nearest] - angles[chosen[k]])) < overlap) overlapped = true;
		}
		if (overlapped) continue;
		chosen[count++] = nearest;
		m_Slots[nearest].Selected = true;
	}
}

void CapsuleGuideCalc::Update(const VEC3& feet, const VEC3& eye, const std::array<ARM_CAPSULE_ITEM, ArmCapsuleCalc::CAPACITY>& items, bool visible, float dt)
{
	// 拾われた枠と、同じ枠に次のカプセルが出たときは、前の矢印を残さない。
	for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
		if (!items[i].Active || Vec3LengthSq(Vec3Sub(items[i].Position, m_Slots[i].Position)) > 0.0f) m_Slots[i] = {};
		m_Slots[i].Position = items[i].Position;
	}
	Select(feet, items);

	const float step = dt / FADE_SECONDS;
	float nearGoal = 1.0f;
	for (const auto& item : items) {
		if (!item.Active || fabsf(item.Position.Y - feet.Y) > NEAR_HEIGHT) continue;
		const float horizontal = hypotf(item.Position.X - feet.X, item.Position.Z - feet.Z);
		nearGoal = fminf(nearGoal, Saturate((horizontal - NEAR_END) / (NEAR_START - NEAR_END)));
	}
	m_NearFade += fmaxf(-step, fminf(step, nearGoal - m_NearFade));

	// カメラ → 自分の水平の向き。この向きの矢印は自分の体に隠れる。
	const float frontX = feet.X - eye.X, frontZ = feet.Z - eye.Z;
	const bool hasFront = hypotf(frontX, frontZ) >= MIN_HORIZONTAL;
	const float frontAngle = atan2f(frontX, frontZ);
	// 消えかけの矢印も1本に数え、空きができてから次の矢印を出す。
	int available = MAX_TARGETS;
	for (auto& slot : m_Slots) {
		if (!visible || !slot.Selected) slot.Fade = Saturate(slot.Fade - step);
		if (slot.Fade > 0.0f) --available;
	}
	m_Count = 0;
	for (int i = 0; i < ArmCapsuleCalc::CAPACITY; ++i) {
		SLOT& slot = m_Slots[i];
		if (visible && slot.Selected) {
			if (slot.Fade <= 0.0f) {
				if (available <= 0) continue;
				--available;
			}
			slot.Fade = Saturate(slot.Fade + step);
		}
		const VEC3 to = Vec3Sub(items[i].Position, feet);
		const float horizontal = hypotf(to.X, to.Z);
		if (slot.Fade <= 0.0f || horizontal < MIN_HORIZONTAL) continue;
		const float offset = hasFront ? fabsf(WrapYaw(atan2f(to.X, to.Z) - frontAngle)) : FRONT_SHOW_ANGLE;
		const float front = Saturate((offset - FRONT_HIDE_ANGLE) / (FRONT_SHOW_ANGLE - FRONT_HIDE_ANGLE));
		const float alpha = slot.Fade * m_NearFade * front;
		if (alpha <= 0.0f) continue;

		CAPSULE_GUIDE_ARROW& arrow = m_Arrows[m_Count++];
		arrow.Type = items[i].Type;
		arrow.DirX = to.X / horizontal;
		arrow.DirZ = to.Z / horizontal;
		arrow.Distance = Vec3Length(to);
		// 遠くなると急に細く短くする。
		const float left = 1.0f - Saturate((arrow.Distance - FULL_DISTANCE) / (MAX_DISTANCE - FULL_DISTANCE));
		arrow.Nearness = left * left * left;
		arrow.Length = Lerp(LENGTH_FAR, LENGTH_NEAR, arrow.Nearness);
		const float toCamera = -cosf(offset);
		if (toCamera > 0.0f) arrow.Length = fminf(arrow.Length, LENGTH_TO_CAMERA / toCamera);
		arrow.Alpha = alpha;
	}
	// あとから描くほど上に重なるので、近いものを後ろに並べる。
	std::sort(m_Arrows, m_Arrows + m_Count, [](const CAPSULE_GUIDE_ARROW& a, const CAPSULE_GUIDE_ARROW& b) { return a.Distance > b.Distance; });
}

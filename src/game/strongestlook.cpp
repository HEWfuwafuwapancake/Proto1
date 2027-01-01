#include "game/strongestlook.h"
#include "physics/strongestlookcalc.h"

// 調整用の値
static constexpr float UNIT = 1.3f / 21.43f; // 輪と巨大拳のモデル 1 の長さ（m。輪の外周の半径 21.43 を 1.3m にする）
static constexpr float ARM_UNIT = 0.00917f; // 手元の腕のモデル 1cm の長さ（m）
static constexpr float ARM_SCALE[CHARACTER_COUNT] = { 1.0f, 1.22f, 1.05f }; // キャラごとの手元の腕の大きさ
static constexpr float FIST_CENTER = 61.8f; // 巨大な腕の根元から拳の中心までの長さ（モデルの単位）
static constexpr float FIST_TIP = 71.0f; // 根元から指先まで
static constexpr float FIST_TOTAL = 77.0f; // 飾るときの全長（節をしまった状態）
static constexpr float RECOIL_UNITS = 1.6f; // 当てたときに装甲が沈む長さ（モデルの単位）
static constexpr float HALO_SPIN = -80.0f; // 内側の輪の回る速さ（度/秒。表から見て時計回り）
static constexpr float BLEND_SECONDS = 0.07f; // クリップを替えるときにつなぐ秒
static constexpr float DISSOLVE_EDGE = 0.22f; // ほどけるきわの光の幅（m）
static constexpr float CUT_EDGE = 0.07f; // 輪を通る所の光の幅（m）
static constexpr const char* CLIP_NAMES[] = { "tap", "charge", "slam", "idle", "equip" };
static_assert(sizeof(CLIP_NAMES) / sizeof(CLIP_NAMES[0]) == static_cast<size_t>(STRONGEST_ARM_CLIP::Count), "クリップの名前を列挙の順に並べる");

static XMVECTOR ToVector(const VEC3& v) { return XMVectorSet(v.X, v.Y, v.Z, 0.0f); }

// 点と、残す側へ向く法線から、切り取る面を作る。
static XMFLOAT4 MakePlane(const VEC3& point, const VEC3& normal)
{
	return { normal.X, normal.Y, normal.Z, -Vec3Dot(point, normal) };
}

// a を b へ向ける、いちばん短い回転
static XMMATRIX ShortestTurn(const VEC3& a, const VEC3& b)
{
	const XMVECTOR from = XMVector3Normalize(ToVector(a)), to = XMVector3Normalize(ToVector(b));
	const float dot = XMVectorGetX(XMVector3Dot(from, to));
	if (dot > 0.99999f) return XMMatrixIdentity();
	if (dot < -0.9999f) return XMMatrixRotationZ(XM_PI);
	return XMMatrixRotationQuaternion(XMQuaternionNormalize(XMVectorSetW(XMVector3Cross(from, to), 1.0f + dot)));
}

StrongestLook::StrongestLook(int hand) : m_Hand(hand)
{
	static constexpr const char* arms[CHARACTER_COUNT] = { "assets/models/strongest/mio.rig.bin",
		"assets/models/strongest/gantetsu.rig.bin", "assets/models/strongest/nova.rig.bin" };
	for (int i = 0; i < CHARACTER_COUNT; ++i) m_Arms[i] = RigModel::Share(arms[i]);
	m_Fist = RigModel::Share("assets/models/strongest/fist.rig.bin");
	m_Portal = RigModel::Share("assets/models/strongest/portal.rig.bin");
	m_Film = PortalFilm::Share();
}

void StrongestLook::StepArm(CHARACTER_TYPE character, STRONGEST_ARM_CLIP clip, float seconds, float dt)
{
	const RIG_DATA& rig = m_Arms[character]->GetData();
	const std::vector<ANIM_TRANSFORM> next = RigCalcSample(rig, RigCalcFindClip(rig, CLIP_NAMES[static_cast<int>(clip)]), seconds);
	if (character != m_Character || m_Pose.size() != next.size()) m_From.clear();
	else if (clip != m_Clip) {
		m_From = m_Pose;
		m_BlendSeconds = 0.0f;
	}
	m_Character = character;
	m_Clip = clip;
	m_Pose = next;
	if (m_From.empty()) return;
	m_BlendSeconds += dt;
	const float weight = AnimCalcBlendWeight(m_BlendSeconds, BLEND_SECONDS);
	if (weight >= 1.0f) {
		m_From.clear();
		return;
	}
	m_Pose = m_From;
	RigCalcBlend(m_Pose, next, weight);
}

VEC3 StrongestLook::GetArmDirection(float yaw) const
{
	const RIG_DATA& rig = m_Arms[m_Character]->GetData();
	if (m_Pose.size() < 3 || rig.Nodes.size() != m_Pose.size()) return { 0.0f, -1.0f, 0.0f };
	// 部品は 肩・ひじ・手首 の順に並ぶ。
	const std::vector<ANIM_MATRIX> globals = RigCalcGlobals(rig, m_Pose);
	const XMVECTOR line = XMVectorSet((globals[2][3][0] - globals[0][3][0]) * GetSide(), globals[2][3][1] - globals[0][3][1], globals[2][3][2] - globals[0][3][2], 0.0f);
	XMFLOAT3 direction;
	XMStoreFloat3(&direction, XMVector3TransformNormal(XMVector3Normalize(line), XMMatrixRotationY(yaw)));
	return { direction.x, direction.y, direction.z };
}

void StrongestLook::DrawArm(const VEC3& shoulder, float yaw, const VEC3& direction, float scale, float glow) const
{
	const RigModel& model = *m_Arms[m_Character];
	if (!model.IsLoaded() || m_Pose.empty()) return;
	const float size = ARM_UNIT * ARM_SCALE[m_Character] * scale;
	const XMMATRIX world = XMMatrixScaling(size * GetSide(), size, size) * XMMatrixRotationY(yaw)
		* ShortestTurn(GetArmDirection(yaw), direction) * XMMatrixTranslation(shoulder.X, shoulder.Y, shoulder.Z);
	RIG_LOOK look;
	look.Glow = glow;
	model.Draw(RigCalcGlobals(model.GetData(), m_Pose), world, look);
}

void StrongestLook::DrawResting(CHARACTER_TYPE character, const VEC3& shoulder, const VEC3& direction, float scale) const
{
	StrongestLook still(*this); // モデルは共有しているので、姿勢だけの写しになる
	still.m_From.clear();
	still.m_Pose.clear();
	still.StepArm(character, STRONGEST_ARM_CLIP::Idle, 0.0f, 0.0f);
	still.DrawArm(shoulder, 0.0f, direction, scale, 1.0f);
}

XMMATRIX StrongestLook::GetPortalWorld(const STRONGEST_PORTAL& portal) const
{
	// Maya と同じ見え方になるよう、右手は裏返した向き、左手はその左右反転で置く。
	const XMVECTOR y = ToVector(portal.Up), z = ToVector(portal.Facing);
	const XMVECTOR x = XMVector3Cross(y, z) * -GetSide();
	XMMATRIX world(x * UNIT, y * UNIT, z * UNIT, XMVectorSet(portal.Center.X, portal.Center.Y, portal.Center.Z, 1.0f));
	return world;
}

void StrongestLook::DrawPortal(const STRONGEST_PORTAL& portal) const
{
	const RIG_DATA& rig = m_Portal->GetData();
	if (!m_Portal->IsLoaded() || portal.Frame <= 0.2f || portal.Frame >= STRONGEST_TAP_LAST_FRAME) return;
	std::vector<ANIM_TRANSFORM> pose = RigCalcSample(rig, 0, portal.Frame / 60.0f);
	const int halo = RigCalcFindNode(rig, "Halo_Spin");
	if (halo >= 0) {
		const float half = XMConvertToRadians(HALO_SPIN * portal.SpinRate * portal.Seconds) * 0.5f;
		pose[halo].Rotation = { 0.0f, 0.0f, sinf(half), cosf(half) };
	}
	RIG_LOOK look;
	look.Glow = portal.Glow;
	m_Portal->Draw(RigCalcGlobals(rig, pose), GetPortalWorld(portal), look);
}

void StrongestLook::DrawFilm(const STRONGEST_PORTAL& portal) const
{
	const RIG_DATA& rig = m_Portal->GetData();
	if (!m_Portal->IsLoaded() || portal.Frame <= 0.2f || portal.Frame >= STRONGEST_TAP_LAST_FRAME) return;
	const ANIM_VEC3 open = RigCalcSample(rig, 0, portal.Frame / 60.0f)[0].Scale;
	PORTAL_FILM_LOOK look;
	look.World = XMMatrixScaling(open.X, open.Y, 1.0f) * GetPortalWorld(portal);
	look.Seconds = portal.Seconds;
	look.SpinRate = portal.SpinRate;
	look.Hole = StrongestLookHole(portal.Extend / UNIT);
	look.Omen = portal.Omen;
	XMMATRIX view, inverse;
	XMFLOAT2 projection;
	Shader_GetBillboardCamera(view, inverse, projection);
	const XMVECTOR eye = inverse.r[3] - XMVectorSet(portal.Center.X, portal.Center.Y, portal.Center.Z, 1.0f);
	look.Front = XMVectorGetX(XMVector3Dot(eye, ToVector(portal.Facing))) >= 0.0f;
	m_Film->Draw(look);
}

void StrongestLook::DrawFist(const STRONGEST_PORTAL& portal, const STRONGEST_FIST& fist) const
{
	const RIG_DATA& rig = m_Fist->GetData();
	if (!m_Fist->IsLoaded() || fist.Dissolve >= 1.0f) return;
	std::vector<ANIM_TRANSFORM> pose = RigCalcSample(rig, 0, fist.Frame / 60.0f);
	const int armour = RigCalcFindNode(rig, "Titan_Greaves");
	if (armour >= 0) pose[armour].Position.Y += RECOIL_UNITS * fist.Recoil;
	// モデルは -Y へ伸び、手の甲が +X。右手と左手は、手の甲を保ったまま裏返す。
	const XMVECTOR along = ToVector(fist.Direction);
	const XMVECTOR back = XMVector3Normalize(ToVector(fist.Back) - along * XMVector3Dot(ToVector(fist.Back), along));
	const XMVECTOR side = XMVector3Cross(along, back) * GetSide();
	const VEC3 root = Vec3Add(portal.Center, Vec3Scale(fist.Direction, fist.Extend - FIST_CENTER * UNIT));
	const XMMATRIX world(back * UNIT, -along * UNIT, side * UNIT, XMVectorSet(root.X, root.Y, root.Z, 1.0f));
	RIG_LOOK look;
	look.Glow = fist.Glow;
	look.EdgeWidth = CUT_EDGE;
	look.ClipA = MakePlane(portal.Center, portal.Facing);
	if (fist.Dissolve > 0.0f) {
		// 指先から輪へ向かって消していく。
		const float tip = fist.Extend + (FIST_TIP - FIST_CENTER) * UNIT;
		const VEC3 point = Vec3Add(portal.Center, Vec3Scale(fist.Direction, tip * (1.0f - fist.Dissolve)));
		look.ClipB = MakePlane(point, Vec3Scale(fist.Direction, -1.0f));
		look.EdgeWidth = DISSOLVE_EDGE;
	}
	m_Fist->Draw(RigCalcGlobals(rig, pose), world, look);
}

void StrongestLook::DrawTrophy(const VEC3& root, const VEC3& direction, float length) const
{
	if (!m_Fist->IsLoaded()) return;
	const float size = length / FIST_TOTAL;
	const XMMATRIX world = XMMatrixScaling(size, size, size) * ShortestTurn({ 0.0f, -1.0f, 0.0f }, direction)
		* XMMatrixTranslation(root.X, root.Y, root.Z);
	m_Fist->Draw(RigCalcGlobals(m_Fist->GetData(), RigCalcSample(m_Fist->GetData(), 0, 0.0f)), world, {});
}

#include "game/armfilm.h"

#ifdef _DEBUG

#include "core/shader.h"
#include "game/character.h"
#include "render/shape.h"
#include <cmath>
#include <cstdlib>
#include <sstream>

// 調整用の値
static constexpr float FILM_FOV = XMConvertToRadians(60.0f);	// 視野角（縦。ゲームのカメラと同じ）
static constexpr float FILM_NEAR_Z = 0.1f;
static constexpr float FILM_FAR_Z = 1000.0f;
static constexpr float GRID_STEP = 2.0f;			// 床の格子の間隔
static constexpr float GRID_LINE = 0.04f;			// 床の格子の線の太さ
static constexpr float GRID_LIFT = 0.01f;			// 床の格子を浮かせる高さ（床とちらつかないように）
static constexpr XMFLOAT4 GRID_COLOR{ 0.32f, 0.5f, 0.3f, 1.0f };	// 床の格子の色（床より暗い緑）
// 腕の名前（アイコン・映像のファイルと同じ英語。ARM_TYPE の順）
static constexpr const char* FILM_ARM_NAMES[ARM_TYPE_NONE] = {
	"tentacle", "hammer", "knuckle", "laser", "katana", "flail", "spear", "missile", "strongest",
};

bool ArmFilm::Parse(const std::string& text, std::string& error)
{
	ARM_FILM_SETUP setup;
	bool hasArm = false;
	std::istringstream items(text);
	std::string item;
	while (std::getline(items, item, ';')) {
		if (item.empty()) continue;
		const size_t equal = item.find('=');
		if (equal == std::string::npos) {
			error = "「名前=値」になっていません：" + item;
			return false;
		}
		const std::string name = item.substr(0, equal), value = item.substr(equal + 1);
		if (name == "arm") {
			for (int type = 0; type < ARM_TYPE_NONE; ++type) {
				if (value == FILM_ARM_NAMES[type]) { setup.Arm = static_cast<ARM_TYPE>(type); hasArm = true; }
			}
			if (!hasArm) { error = "知らない腕の名前：" + value; return false; }
			continue;
		}
		char* end = nullptr;
		const float number = std::strtof(value.c_str(), &end);
		if (value.empty() || *end != '\0') { error = "数ではありません：" + item; return false; }
		if (name == "target") setup.TargetDistance = number;
		else if (name == "side") setup.TargetSide = number;
		else if (name == "percent") setup.TargetPercent = number;
		else if (name == "azimuth") setup.Azimuth = number;
		else if (name == "elevation") setup.Elevation = number;
		else if (name == "distance") setup.Distance = number;
		else if (name == "ahead") setup.Ahead = number;
		else if (name == "height") setup.Height = number;
		else if (name == "character" && number >= 0.0f && number < CHARACTER_COUNT) setup.Character = static_cast<int>(number);
		else { error = "知らない名前：" + name; return false; }
	}
	if (!hasArm) { error = "arm= がありません"; return false; }
	m_Setup = setup;
	m_Active = true;
	return true;
}

float ArmFilm::GetPlayerYaw() const
{
	return XM_PIDIV2; // +X 向き（向き 0 が +Z）
}

XMFLOAT3 ArmFilm::GetTargetPosition() const
{
	// +X 向きの右は -Z。
	const XMFLOAT3 start = GetPlayerStart();
	return { start.x + m_Setup.TargetDistance, start.y, start.z - m_Setup.TargetSide };
}

void ArmFilm::SetCamera(float aspect) const
{
	const XMFLOAT3 start = GetPlayerStart();
	const XMVECTOR focus = XMVectorSet(start.x + m_Setup.Ahead, start.y + m_Setup.Height, start.z, 1.0f);
	// 前（+X）を 0 度、右（-Z）を 90 度として、横の向きを決め、上へ傾ける。
	const float azimuth = XMConvertToRadians(m_Setup.Azimuth);
	const float elevation = XMConvertToRadians(m_Setup.Elevation);
	const XMVECTOR offset = XMVectorSet(cosf(azimuth) * cosf(elevation), sinf(elevation), -sinf(azimuth) * cosf(elevation), 0.0f);
	const XMVECTOR eye = XMVectorAdd(focus, XMVectorScale(offset, m_Setup.Distance));
	Shader_SetViewMatrix(XMMatrixLookAtLH(eye, focus, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)));
	Shader_SetProjectionMatrix(XMMatrixPerspectiveFovLH(FILM_FOV, aspect, FILM_NEAR_Z, FILM_FAR_Z));
}

void ArmFilm::DrawFloorGrid() const
{
	const float h = FLOOR_HALF_SIZE;
	for (float p = -h; p <= h + 0.001f; p += GRID_STEP) {
		ShapeDrawBoxAlong({ p, GRID_LIFT, -h }, { p, GRID_LIFT, h }, GRID_LINE, GRID_LIFT, GRID_COLOR);
		ShapeDrawBoxAlong({ -h, GRID_LIFT, p }, { h, GRID_LIFT, p }, GRID_LINE, GRID_LIFT, GRID_COLOR);
	}
}

#endif

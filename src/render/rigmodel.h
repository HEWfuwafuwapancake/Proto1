#pragma once
#include "core/shader.h"
#include "render/rigcalc.h"
#include <memory>

/// @file rigmodel.h
/// @brief .rig.bin（部品の親子の動きを持つモデル）の描画

/// @brief 部品のモデルを描くときの見え方
struct RIG_LOOK
{
	XMFLOAT4 ClipA{ 0.0f, 0.0f, 0.0f, 1.0f }; ///< 切り取る面1（xyz：残す側へ向く法線、w：ずれ。法線が 0 なら切らない）
	XMFLOAT4 ClipB{ 0.0f, 0.0f, 0.0f, 1.0f }; ///< 切り取る面2（ClipA と同じ）
	float Glow = 1.0f; ///< 合図で光る部品の明るさ（1 で元の色）
	float EdgeWidth = 0.0f; ///< 切り口に付ける紫の光の幅（m。0 なら付けない）
};

/// @brief 輪の中の膜の見え方
struct PORTAL_FILM_LOOK
{
	XMMATRIX World = XMMatrixIdentity(); ///< 輪の行列（輪の面が XY、拳の出る側が +Z）
	bool Front = true; ///< 見えている側を設定する（true：拳の出る側、false：裏側）
	float Seconds = 0.0f; ///< 渦を回す秒
	float SpinRate = 1.0f; ///< 渦の回る速さの倍率（逆回りは負）
	float Hole = 0.0f; ///< 腕が通っている穴の半径（モデルの単位）
	float Omen = 0.0f; ///< 撃つ直前に膜へ浮かぶ拳の模様の濃さ（0〜1）
};

/// @brief 部品の親子で動くモデル
class RigModel
{
public:
	RigModel() = default;
	RigModel(const RigModel&) = delete;
	RigModel& operator=(const RigModel&) = delete;
	/// @brief 作ったバッファを解放する
	~RigModel();
	/// @brief 同じファイルは1つだけ読み、使う人がいる間だけ持つ
	/// @param path .rig.bin のパス
	/// @return モデル（読めなかったときは、何も描かない空のモデル）
	static std::shared_ptr<RigModel> Share(const char* path);
	/// @brief 部品とクリップを取得する
	const RIG_DATA& GetData() const { return m_Data; }
	/// @brief 描けるモデルか取得する
	bool IsLoaded() const { return m_Vertices != nullptr; }
	/// @brief 姿勢を指定して描く（左右を反転した行列でも、面の表裏を合わせる）
	/// @param globals 全部品のモデル空間の行列（RigCalcGlobals の結果）
	/// @param world ワールド行列
	/// @param look 切り取りと光
	void Draw(const std::vector<ANIM_MATRIX>& globals, const XMMATRIX& world, const RIG_LOOK& look) const;

private:
	bool Load(const char* path);
	RIG_DATA m_Data;
	ID3D11Buffer* m_Vertices = nullptr;
	ID3D11Buffer* m_Indices[2]{}; // 0：そのまま、1：左右を反転したとき用に三角形を裏返したもの
};

/// @brief 輪の中に張る半透明の膜を1枚描く
class PortalFilm
{
public:
	PortalFilm() = default;
	PortalFilm(const PortalFilm&) = delete;
	PortalFilm& operator=(const PortalFilm&) = delete;
	/// @brief 作ったバッファと設定を解放する
	~PortalFilm();
	/// @brief 使う人がいる間だけ、1つを共有する
	static std::shared_ptr<PortalFilm> Share();
	/// @brief 膜を描く（奥行きは比べるだけで書かない。不透明な物をすべて描いたあとに呼ぶ）
	void Draw(const PORTAL_FILM_LOOK& look) const;

private:
	bool Create();
	ID3D11Buffer* m_Quad = nullptr;
	ID3D11DepthStencilState* m_ReadDepth = nullptr;
};

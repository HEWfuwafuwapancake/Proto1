#pragma once

#include "physics/collision.h"
#include "physics/randomcalc.h"
#include "physics/stagecalc.h"
#include <array>
#include <cmath>

/// @brief 足場に置かれた腕カプセルの状態
struct ARM_CAPSULE_ITEM
{
	VEC3 Position; ///< 足場の上面にある配置点
	int Type;      ///< 袋から引いた腕の種類の番号
	bool Active;   ///< 拾えるカプセルが入っているか
};

/// @brief 腕カプセルの出現と取得の判定を管理する
class ArmCapsuleCalc
{
public:
	/// @brief 同時に置けるカプセルの最大数
	static constexpr int CAPACITY = 16;
	/// @brief 袋に入れる腕の種類の数
	static constexpr int TYPE_COUNT = 8;
	/// @brief 最初の個数と出現間隔を設定する（個数は0〜最大数、秒数は正の値。配置は次のStartで戻す）
	void SetAmount(int initialCount, double spawnSeconds);

	/// @brief 種とステージを受け取り、試合開始時のカプセルを配置する
	void Start(const STAGE& stage, uint32_t seed);
	/// @brief 試合の経過秒数 dt に出現の速さの倍率 rate を掛けて足し、出現間隔ごとに空き枠へカプセルを置く
	/// @param stage ステージ
	/// @param dt 経過秒数
	/// @param rate 出現の速さの倍率（2 なら間隔が半分になる。最強カプセルが出る残り時間からは 2）
	void Step(const STAGE& stage, float dt, float rate = 1.0f);
	/// @brief 体と重なる有効なカプセルのうち最も若い枠番号を取得する（なければ -1）
	int FindTouching(const CAPSULE& body) const;
	/// @brief 拾われたカプセルの枠を空ける
	void Remove(int index);
	/// @brief 練習用の固定カプセルを指定する
	void SetFixedItems(const std::array<ARM_CAPSULE_ITEM, CAPACITY>& items) { m_Items = items; }
	/// @brief 指定した固定カプセルを復活させる
	void Restore(int index) { m_Items[index].Active = true; }
	/// @brief 配置の一覧を取得する（Active の枠だけが拾える）
	const std::array<ARM_CAPSULE_ITEM, CAPACITY>& GetItems() const { return m_Items; }

private:
	void Spawn(const STAGE& stage);
	VEC3 ChoosePosition(const STAGE& stage);
	float NearestDistanceSq(const VEC3& position) const;
	int DrawType();

	std::array<ARM_CAPSULE_ITEM, CAPACITY> m_Items{};
	RandomCalc m_Random;
	int m_Bag[TYPE_COUNT]{};
	int m_NextType = TYPE_COUNT;
	double m_SpawnElapsed = 0.0;
	int m_InitialCount = 8;
	double m_SpawnSeconds = 1.5;
};

/// @brief ドーム内で回転する腕の静止ポーズ
struct CapsulePose
{
	VEC3 Shoulder; ///< 赤道の中心から肩までの変位
	VEC3 Direction; ///< 肩から手先へ向かう単位ベクトル
	float Scale; ///< 装備に対する倍率

	/// @brief 腕の長さに合わせて中心をそろえ、秒数に応じて回す
	static CapsulePose Make(float radius, float seconds, float length)
	{
		const float angle = seconds * 1.7f;
		const VEC3 dir{ 0.96f * cosf(angle), 0.28f, 0.96f * sinf(angle) };
		const float half = radius * 0.66f;
		return { { -dir.X * half, radius * 0.45f - dir.Y * half, -dir.Z * half }, dir, 2 * half / length };
	}
};

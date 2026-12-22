#pragma once

/// @file kobannercalc.h
/// @brief 撃破（場外にした）ときの「KO!」の文字と、ほかの人へのお知らせの動きの計算（DirectX を使わない。描くのは game/hud）

/// @brief 撃破のお知らせ1件
struct KO_NOTICE
{
	int Killer = -1;	///< 場外にした人のスロット番号（0〜3）
	int Victim = -1;	///< 場外になった人のスロット番号（0〜3）
	float Age = 0.0f;	///< 出てからの秒数
};

/// @brief 一度に覚えておけるお知らせの数
static constexpr int KO_NOTICE_MAX = 4;

/// @brief 撃破のお知らせを新しい順に覚え、時間がたったものを消す
class KoNoticeCalc
{
public:
	/// @brief お知らせを全部消す
	void Reset(void) { m_Count = 0; }

	/// @brief お知らせを先頭（いちばん新しい）に足す（いっぱいなら、いちばん古いものを消す）
	/// @param killer 場外にした人のスロット番号
	/// @param victim 場外になった人のスロット番号
	void Add(int killer, int victim);

	/// @brief 全部のお知らせの秒数を進め、lifeSeconds を過ぎたものを消す
	/// @param dt 進める秒数
	/// @param lifeSeconds お知らせを出しておく秒数
	void Update(float dt, float lifeSeconds);

	/// @brief 今あるお知らせの数を取得する
	int GetCount(void) const { return m_Count; }

	/// @brief お知らせを取得する
	/// @param index 0 がいちばん新しい（0〜GetCount()-1）
	const KO_NOTICE& Get(int index) const { return m_Notices[index]; }

private:
	KO_NOTICE m_Notices[KO_NOTICE_MAX]; // 新しい順
	int m_Count = 0;
};

/// @brief 「KO!」の文字の動き方
struct KO_BANNER_PARAMS
{
	float PopSeconds;	///< 大きく出てから、ふつうの大きさに縮むまでの秒数
	float PopScale;		///< 出た瞬間の大きさ（ふつうの大きさを 1 とした倍率）
	float HoldSeconds;	///< ふつうの大きさで止まっている秒数
	float FlySeconds;	///< 左上の KO 数へ飛んでいって消えるまでの秒数
	float FlyEndScale;	///< 飛び終わったときの大きさ（倍率）
};

/// @brief ある時点の「KO!」の文字の様子
struct KO_BANNER_POSE
{
	float Scale;	///< 大きさ（ふつうの大きさを 1 とした倍率）
	float Fly;		///< 真ん中から KO 数への進み具合（0：真ん中、1：KO 数に着いた）
	float Alpha;	///< 不透明さ（0〜1。0 なら描かない）
};

/// @brief 出てからの秒数から、「KO!」の文字の大きさ・位置・不透明さを求める
/// @param age 出てからの秒数
/// @param params 動き方
/// @return その時点の様子（全部終わったら Alpha が 0）
KO_BANNER_POSE KoBannerCalcPose(float age, const KO_BANNER_PARAMS& params);

/// @brief 「KO!」の文字を出しておく全部の秒数を求める
/// @param params 動き方
/// @return 縮む・止まる・飛ぶ秒数の合計
float KoBannerCalcLife(const KO_BANNER_PARAMS& params);

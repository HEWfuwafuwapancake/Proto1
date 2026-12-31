#pragma once

#include "game/arm.h"
#include "game/fightermanager.h"
#include "game/strongestlook.h"
#include "physics/collision.h"
#include "physics/spearcalc.h"
#include "physics/strongestcalc.h"

/// @file arm_strongest.h
/// @brief 最強アーム（試合の残り60秒から出る特別な腕）の入力・異空間の巨大拳・飛び込み叩きつけと描画

/// @brief 単押しで押した手の側の後ろに開いた輪から巨大な拳を打ち込み、長押しで飛び込んで地面を叩きつける腕（耐久なし。試合が終わるまで残る）
class StrongestArm : public Arm
{
public:
	/// @brief 見た目のモデルを読み、待機状態にする
	/// @param hand 左 0・右 1
	/// @param links 腕が使うゲームの部品への参照
	StrongestArm(int hand, const ARM_LINKS& links);
	/// @brief 輪の構え・拳・跳躍・叩きつけ・後隙と衝撃波を進め、当たりを調べて効かせる
	/// @param input このフレームの腕の入力（単押しで巨大拳、長押しで飛び込み叩きつけ）
	void Update(const ARM_INPUT& input) override;
	/// @brief キャラごとの手元の腕と、輪の枠・巨大な腕・拳を描画する
	void Draw() override;
	/// @brief 表彰台のポーズに合わせて装備本体だけを描く
	void DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3& tip, float size) const override;
	/// @brief カプセルに、3体共通の小さな巨大拳を飾る
	void DrawDisplay(const VEC3& root, const VEC3& dir, float size) const override;
	/// @brief 長押しの軌道・途中の姿・叩く範囲の輪を、使っている本人の画面だけに描画する（跳んでいる間は輪だけ）
	void DrawGuide() const override;
	/// @brief 輪の中の半透明の膜を描画する
	void DrawFading() const override;
	/// @brief 広がっている衝撃波を描画する（持ち主が復活待ち・点滅中でも描く）
	void DrawLeftover() override;
	/// @brief 待機へ戻す（構えの途中なら拳を出さない。広がっている衝撃波も消す）
	void Reset() override;
	/// @brief 外したら待機へ戻し、次に着けたときに装着の動きから見せる
	void Unequip() override;
	/// @brief 攻撃を受けたときなどに動作を中断し、開いていた輪を閉じる（もう広がっている衝撃波は残して進める）
	void Interrupt() override;
	/// @brief 待機以外なら true を返す
	bool IsActive() const override;
	/// @brief 敵をつかまないので、常に false を返す
	bool IsHolding() const override;
	/// @brief 跳躍・後隙の間は反対の手の入力を止めるので true を返す
	bool LocksOtherHand() const override;
	/// @brief 長押しが発動すると跳躍を始められるなら true を返す
	bool WillLockOtherHandOnHoldTrigger() const override;
	/// @brief 輪の構えと長押しの構えの間は歩く速さを 30%、拳・跳躍・後隙の間は 0 にする
	float GetMoveScale() const override;
	/// @brief 拳・跳躍・後隙の間はジャンプをできなくする
	bool BlocksJump() const override;
	/// @brief 拳・跳躍・後隙の間はダッシュをできなくする
	bool BlocksDash() const override;
	/// @brief 跳躍の間の体を1フレーム動かし、着地・場外を記録する
	/// @param body 移動を適用する体
	/// @param pressed 使わない（跳んだあとの入力では動きを変えない）
	/// @param dt 1フレームの秒数
	/// @return 跳躍の間は体の移動をこの腕が行うので true
	bool StepBodyMotion(PlayerBodyCalc& body, bool pressed, float dt) override;
	/// @brief 叩きつけたあとの後隙を取得する（画面のゲージと、ゆっくりした揺れに使う）
	/// @return 後隙の残りと全体の秒
	ARM_RECOVERY GetRecovery() const override;
	/// @brief 跳躍の着地では、共通の土ぼこりの代わりに、円周から散る□を出す
	/// @return 跳躍の間は true
	bool ReplacesLandingDust() const override { return m_State == State::Leap; }
	/// @brief 単押し・構え・飛び込み・叩きつけの体の動きを取得する
	ARM_BODY_CLIP GetBodyClip() const override;
	/// @brief 飛び込み中と着地後は両手で同じ姿勢を取るので true を返す
	bool PosesBothHands() const override;

private:
	enum class State { Idle, Windup, Fist, FistRecover, Charge, Leap, SlamRecover };
	void StopMotion(); // 動作だけを待機へ戻す（衝撃波は残す）
	void FireFist();
	void UpdateFist(float dt);
	void StartLeap();
	void Slam(const VEC3& feet);
	void UpdateWave(float dt);
	void HitTarget(int target, const VEC3& launch, float damage, float power);
	VEC3 GetRingCenter() const; // 押した手の側の後ろの、輪の中心
	VEC3 GetFeet() const;
	void PlanLeap(); // 今の位置と狙いから、跳躍と案内を決める（構えの間は毎フレーム、跳ぶ瞬間にもう一度）
	void ShowRing(const VEC3& center, const VEC3& facing, const VEC3& up, float radius) const; // F8 の表示に輪を水色の十字で出す
	VEC3 GetSlamRing(int side) const; // 長押しの左右の輪の中心（左 0・右 1）
	float GetTapFrame() const; // 単押しを始めてからのコマ（単押しの間だけ使う）
	float GetSlamFrame() const; // 長押しの体と手元のクリップのコマ（跳躍と着地後だけ使う）
	float GetLandingTime() const; // 跳んでから着地するまでの秒（着地しないなら負）
	void StepBody(float dt); // 下半身と空中の動きを混ぜる割合を進める
	void SpawnDissolve() const; // ほどけていく拳のきわから紫の粒を出す
	int GetScene(STRONGEST_PORTAL (&portals)[2], STRONGEST_FIST (&fists)[2]) const; // 今出ている輪と拳（出ている数を返す）
	float Calm(float glow) const; // 「光と揺れをおさえる」なら光の強さを弱める
	State m_State = State::Idle;
	float m_Time = 0.0f; // 今の状態に入ってからの秒数
	STRONGEST_FIST_PATH m_FistPath{}; // 撃った巨大拳の通り道
	HitRecord m_Hits; // 1回の拳・1回の叩きつけで同じ相手に2回当てない記録
	VEC3 m_LeapDirection{ 0.0f, 0.0f, 1.0f }; // 跳ぶ水平の向き
	STRONGEST_LEAP m_Leap{}; // 跳躍の足元と進み具合
	SPEAR_FLIGHT_STEP m_FlightStep{}; // 跳躍の最後のフレームの結果
	STRONGEST_LEAP_GUIDE m_Guide{}; // 跳躍の予測（構えの間の案内と、着地の時刻）
	bool m_WaveActive = false; // 衝撃波が広がっている間は true
	bool m_WaveDust = false; // 輪が広がり始めたときに散る□を出すかを保持する（true：これから出す、false：出した・出さない）
	VEC3 m_WaveCenter{}; // 衝撃波の中心（叩きつけた地点）
	float m_WaveRadius = 0.0f; // 衝撃波の今の半径
	float m_WaveMaxRadius = 0.0f; // 衝撃波がフィールド全体に届く半径
	HitRecord m_WaveHits; // 1回の衝撃波で同じ相手を2回スタンさせない記録
	VEC3 m_WaveFeet[FIGHTER_COUNT]{}; // 全員の前のフレームの足元（波の通過を調べる）
	// ここから下は見た目だけに使う。
	StrongestLook m_Look;
	float m_ChargeTime = 0.0f; // 構え始めてからの秒
	float m_HitTime = -1.0f; // 巨大拳を当ててからの秒（負なら当てていない）
	float m_Spin = 0.0f; // 輪の内側を回す秒
	float m_EquipTime = 0.0f; // 着けてからの秒
	float m_Legs = 1.0f; // 攻撃の体の動きを下半身に重ねる割合（歩いている間は 0）
	float m_Air = 0.0f; // 空中の体の動きを混ぜる割合
	float m_LastY = 0.0f; // 前のフレームの足元の高さ
	STRONGEST_PORTAL m_Closing[2]; // 中断したときに、閉じていく輪
	int m_ClosingCount = 0;
	float m_ClosingTime = 0.0f;
};

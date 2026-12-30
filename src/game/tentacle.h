#pragma once

#include "game/arm.h"
#include "physics/armphasecalc.h"
#include "physics/combocalc.h"
#include "physics/tentaclecalc.h"
#include "physics/tentacleropecalc.h"

/// @file tentacle.h
/// @brief 触手（単押しで敵をつかむ・足場へ飛ぶ。つかんでいる間は単押しの連打で締め付け、時間が来たら投げる。長押しで周囲を1回転）

/// @brief 片手の触手の状態・モデルと、命中・保持・投げ・足場への引っぱり・回転・描画を管理する
class TentacleArm : public Arm
{
public:
	/// @brief 片手のモデルを読み、待機状態にする（ダミー初期化後）
	/// @param hand 左 0・右 1
	/// @param links 腕が使うゲームの部品への参照
	TentacleArm(int hand, const ARM_LINKS& links);
	/// @brief 保持している敵をダメージなしで離して終了する
	~TentacleArm() override;
	/// @brief 左右の腕を接続し、足場への引っぱりを後から付いた手へ渡せるようにする（起動時に1回）
	/// @param other 反対の手の触手
	void ConnectOtherArm(TentacleArm& other);
	/// @brief カメラ更新後に入力・命中・保持・投げ・引っぱり・回転を更新する
	/// @param input このフレームの腕の入力（単押しで伸ばす・投げる、長押しで回転する）
	void Update(const ARM_INPUT& input) override;
	/// @brief OBJ をつないで触腕を描く（読み込み失敗時は球）
	void Draw() override;
	/// @brief 表彰台のポーズに合わせて装備本体だけを描く
	void DrawPodium(const VEC3& shoulder, const VEC3& dir, const VEC3& tip, float size) const override;
	/// @brief つかんでいる敵をダメージなしで離し、引っぱりと回転もやめて待機状態に戻す
	void Reset() override;
	/// @brief 攻撃を受けて止められたときに呼ぶ（つかんでいたら離して、つかみが外れたときの待ちを付ける）
	void Interrupt() override;
	/// @brief 伸長・保持・収縮・引っぱり・回転中なら true を返す
	bool IsActive() const override;
	/// @brief 保持中なら true を返す
	bool IsHolding() const override;
	/// @brief 伸ばしている間・引っぱり・回転の間だけ体の向きを止める（つかんでいる間は歩く向きへ振り向き、つかんだ敵もついて回る）
	bool LocksFacing() const override;
	/// @brief 腕を戻している間・回転中・投げる振り回しの間を除いて単押しを受け付ける（つかんでいる間は締め付け、引っぱり中は取りやめになる）
	bool CanTakeTap() const override;
	/// @brief 腕が待機で回転もしていないなら true を返す
	bool CanTakeHold() const override;
	/// @brief 伸長・保持・投げ・回転のクリップを取得する（回転を優先）
	ARM_BODY_CLIP GetBodyClip() const override;

protected:
	/// @brief 付け根の箱の中央が体の取付口に来るよう、取付位置を上げる
	VEC3 GetMountOffset() const override;

private:
	void DrawClaw(const VEC3& start, const VEC3& end, const VEC3& down, float scale, float opening, const XMFLOAT4& color) const;
	int m_FingerModel = -1;
	float m_Opening = 0.38f; // 爪の開き。左右で独立
	VEC3 HoldPosition(float side, float forward, float height) const;
	VEC3 GetComboHoldPosition(const VEC3& hold, const VEC3& origin) const;
	void StepRope(const VEC3& origin, float idleLength, float modelScale);
	void StepBend(const VEC3& anchor, const VEC3& tip, const VEC3& right);
	bool CanAnchor() const;
	void StartReach(const TENTACLE_TARGET* targets, const VEC3& origin, const VEC3& cameraForward, VEC3& aim, STAGE_GRIP& grip, bool& hasGrip) const;
	void StopPulling();
	void StepPull(const TENTACLE_EVENT& event, float dt);
	void StepSpin(const ARM_INPUT& input, float dt);
	VEC3 GetSpinTip() const;
	ArmPhaseCalc m_Spin; // 長押しの溜め → 回転 → 休み
	HitRecord m_SpinHits; // 1回の回転で当たった相手
	VEC3 m_SpinForward = { 0.0f, 0.0f, 1.0f }; // 回転を始めた向き
	float m_SpinReach = 0.0f; // 回転前後の展開率（描画専用）
	float m_SpinAngle = 0.0f; // 回転し終わった角度（ラジアン）
	bool m_ReachPending = false; // 単押しの結果が未確定ならtrue
	bool m_SpinConsumed = false; // 今の回転で耐久を消費したか
	TentacleArm* m_OtherArm = nullptr; // 反対の手の触手（起動時につなぐ）
	bool m_Pulling = false; // 左右のうち、後から付いて引っぱりを受け持つ手だけ true
	TentacleCalc m_Arm;
	TENTACLE_STATE m_ClipState = TENTACLE_IDLE; // 描画用の経過秒を数える状態
	float m_StateClipElapsed = 0.0f; // 今の状態になってからの秒（描画だけ）
	float m_ThrowClipElapsed = -1.0f; // 投げてからの秒（負なら投げの描画なし）
	int m_GrabStep = 0; // つかみの段（0：つかんでいない、1：つかんでいる（自動で締め付け）、2：投げるために振り回している）
	ComboCalc m_Cooldown; // 投げたあとの、この腕で攻撃できない時間
	float m_ComboTime = 0.0f; // 今の段になってからの秒
	float m_SinceSqueeze = 0.0f; // 最後に締め付けてからの秒（引き寄せる見た目に使う）
	int m_Squeezes = 0; // 今のつかみで締め付けた回数
	int m_BaseModel = -1;
	int m_SegmentModel = -1;
	int m_TipModel = -1;
	TentacleRopeCalc m_Rope; // 付け根からぶら下がる節の鎖の物理（描画だけ）
	float m_RopeTime = -1.0f; // 鎖を最後に進めたゲームの経過秒（1フレームに1回だけ進める）
	TentacleBendCalc m_Bend; // 付け根と先端の間の点のずれ（しなり。描画だけ）
	VEC3 m_BendTip = {}; // 前のフレームの、箱の下端から見た先端（描画だけ）
	bool m_HasBendTip = false; // m_BendTip を記録したか
	float m_BendTime = -1.0f; // しなりを最後に進めたゲームの経過秒（1フレームに1回だけ進める）
	float m_RopeScale = 0.0f; // 鎖を並べたときの大きさ（キャラが替わったら並べ直す）
};
